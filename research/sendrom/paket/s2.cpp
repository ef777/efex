// SENDROM 2. K0/K2 plain-byte source coding experiment on trusted local inputs.
// No cryptographic protocol, no external packet parser. Only the sender reads the source.
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>
#include <cmath>
#include <cstdlib>
#include <openssl/sha.h>
#include <zlib.h>
using namespace std;
using B=uint8_t; using Buf=vector<B>; using U=uint64_t;
using Digest=array<B,32>;
constexpr int O=5;
void test(bool b){ if(!b) throw runtime_error("experiment invariant"); }
Digest digest(const Buf& b){ Digest d{}; SHA256(b.data(),b.size(),d.data()); return d; }
static int checkBits=32;
unsigned crc(const Buf& b){return unsigned(crc32(0,b.data(),b.size())) & (0xffffffffu>>(32-checkBits));}
Buf load(const string& f){ if(f=="-")return {}; ifstream s(f,ios::binary|ios::ate);
    if(!s||s.tellg()<0||s.tellg()>2*1024*1024) throw runtime_error("input size or path");
    Buf b(size_t(s.tellg()),0);s.seekg(0); if(!s.read((char*)b.data(),b.size()))throw runtime_error("read"); return b;}
U draw(U& s){U z=(s+=0x9e3779b97f4a7c15ULL);z=(z^(z>>30))*0xbf58476d1ce4e5b9ULL;
    z=(z^(z>>27))*0x94d049bb133111ebULL;return z^(z>>31);}
struct Projection{
    int n,w;
    vector<array<B,256>> lut,inv;
    Projection(int n,int w,U seed):n(n),w(w),lut((w+1)*n),inv(2*n){
        for(int i=0;i<n;i++)for(int d=0;d<=w;d++){
            array<B,8> r{1,2,4,8,16,32,64,128};
            for(int k=0;k<64;k++){ int a=draw(seed)%8,b=(a+1+draw(seed)%7)%8;r[a]^=r[b]; }
            auto& t=lut[i*(w+1)+d];
            t[0]=0;for(int b=1;b<256;b++)t[b]=t[b&(b-1)]^r[countr_zero(unsigned(b))];
            if(!d||d==w)for(int b=0;b<256;b++)inv[2*i+(d==w)][t[b]]=b;
        }
    }
    B val(int i,int d,B b)const{return lut[i*(w+1)+d][b];}
    Buf project(const Buf& x)const{Buf y(n+w); for(int i=0;i<n;i++)for(int d=0;d<=w;d++)y[i+d]^=val(i,d,x[i]); return y;}
};
int kbits(int j,int q8){return ((j+1)*q8)/8-(j*q8)/8;}
int mask(int j,int q8){return (1<<kbits(j,q8))-1;}
struct Bits{
    Buf bytes; size_t pos=0;
    void add(unsigned x,int n){ for(int i=0;i<n;i++,pos++){ if(pos%8==0)bytes.push_back(0);
        bytes.back()|=((x>>i)&1)<<(pos%8); } }
    unsigned get(int n){test(pos+n<=8*bytes.size());unsigned x=0;
        for(int i=0;i<n;i++,pos++)x|=unsigned((bytes[pos/8]>>(pos%8))&1)<<i;
        return x;}
};
// Each increment uses the same ordered low planes. At completion omit extra tail planes.
int kept(int j,int q8,int n){return (q8==64&&j>=n)?0:kbits(j,q8);}
struct Tx{
    Buf y;unsigned c;
    Tx(const Buf& x,const Projection& p):y(p.project(x)),c(crc(x)){}
    void send(Bits& f,int from,int to,int n)const{
        if(!from) f.add(c,checkBits);
        for(int j=0;j<int(y.size());j++){
            int a=kept(j,from,n),b=kept(j,to,n);
            if(b>a)f.add(y[j]>>a,b-a);
        }
    }
};
// Model is trained exclusively with side text and previously accepted records.
struct Counts{
    array<unsigned,256> c{}; unsigned total=0,types=0;
    array<float,256> score{}; int epoch=-1;
};
struct LM{
    unordered_map<U,Counts> t; int epoch=0;
    static U key(U h,int o){return (U(o)<<56)|(h&((U(1)<<(8*o))-1));}
    void learn(const Buf& x,bool rev){
        U h=0;
        for(int i=0;i<int(x.size());i++){B b=rev?x[x.size()-1-i]:x[i];
            for(int o=0;o<=min(i,O);o++){auto& e=t[key(h,o)];e.types+=(e.c[b]++==0); e.total++;}
            h=h*256+b;
        }
        epoch++;
    }
    const float* scores(U h,int len){
        int d=min(len,O);Counts* p=nullptr;
        for(;d>=0;d--){auto it=t.find(key(h,d));if(it!=t.end()){p=&it->second;break;}}
        if(!p){p=&t[0];d=0;}
        if(p->epoch!=epoch){
            array<double,256> v;v.fill(1.0/256);
            for(int o=0;o<=d;o++){
                auto it=t.find(key(h,o));if(it==t.end()||!it->second.total)continue;
                auto& e=it->second; double g=1.0/(e.total+e.types);
                for(int b=0;b<256;b++)v[b]=(e.c[b]+e.types*v[b])*g;
            }
            for(int b=0;b<256;b++)p->score[b]=log2(0.996*v[b]+0.004/256);
            p->epoch=epoch;
        }
        return p->score.data();
    }
};
struct Rx{
    int n,w,q=0; unsigned c=0; Buf y,done,hint;
    // Receiver-only version hint, never transmitted. Whole-block offsets only.
    void align(const Projection& p,const Buf& local,const Buf& alt,int index,int radius){
        hint.clear();
        int best=-1,offset=0;
        double base=0;
        for(int j=0;j<n+w;j++)base+=1.0/(1<<kbits(j,q));
        const Buf* selected=&local;
        for(const Buf* window:{&local,&alt}){
        const auto& ref=*window;
        for(int t=max(0,index-radius);t<=min(int(ref.size())-n,index+radius);t++){
            Buf v=p.project(Buf(ref.begin()+t,ref.begin()+t+n));
            int hits=0;
            for(int j=0;j<n+w;j++)hits+=((v[j]&mask(j,q))==y[j]);
            if(hits>best){best=hits;offset=t;selected=window;}
        }
        }
        if(best>=base+0.30*(n+w-base))hint=Buf(selected->begin()+offset,selected->begin()+offset+n);
    }
    explicit Rx(const Projection& p):n(p.n),w(p.w),y(n+w){}
    void receive(Bits& f,int next){
        if(!q)c=f.get(checkBits);
        for(int j=0;j<n+w;j++){
            int a=kept(j,q,n),b=kept(j,next,n);
            if(b>a)y[j]|=f.get(b-a)<<a;
        }
        q=next;
    }
    bool accept(const Projection& p,const Buf& x){
        if(crc(x)!=c)return false;
        Buf a=p.project(x);
        for(int j=0;j<n+(q==64?0:w);j++) if((a[j]&mask(j,q))!=y[j])return false;
        done=x;return true;
    }
    void exact(const Projection& p){
        Buf x(n);
        for(int i=0;i<n;i++){
            B r=y[i];for(int d=1;d<=min(i,w);d++)r^=p.val(i-d,d,x[i-d]);x[i]=p.inv[i*2][r];
        }
        test(accept(p,x));
    }
};
struct Path{U h;float s;int parent;B b;};
struct Trace{int parent;B b;};
struct Beam{
    vector<Trace> hist; int L,n;bool rev;vector<int> sizes;
    Beam(int n,int L,bool rev):hist((n+1)*L),L(L),n(n),rev(rev),sizes(n+1){}
    void restore(Buf& x,int len,int id)const{
        for(int k=len;k>0;k--){auto& t=hist[k*L+id];x[rev?n-k:k-1]=t.b;id=t.parent;}
    }
    bool try_read(Rx& rx,const Projection& p,LM& lm,const Buf& ctx){
        U h=0;for(B b:ctx)h=h*256+b;
        vector<Path> beam(1,Path{h,0,0,0}),next;next.reserve(L*128);
        for(int k=0;k<n;k++){
            int i=rev?n-1-k:k,j=rev?i+p.w:i,nb=kbits(j,rx.q),step=1<<nb;
            next.clear();
            for(int r=0;r<int(beam.size());r++){
                auto a=beam[r];B need=rx.y[j];
                for(int d=1;d<=min(p.w,k);d++) need^=p.val(rev?i+d:i-d,rev?p.w-d:d,B(a.h>>(8*(d-1))));
                const float *sc=lm.scores(a.h,k+int(ctx.size()));
                for(int u=need&(step-1);u<256;u+=step){
                    B b=p.inv[2*i+int(rev)][u];next.push_back({a.h*256+b,a.s+sc[b]+((!rx.hint.empty()&&b==rx.hint[i])?9.f:0.f),r,b});}
            }
            if(int(next.size())>L){
                nth_element(next.begin(),next.begin()+L,next.end(),[](const Path&a,const Path&b){
                    if(a.s!=b.s)return a.s>b.s;
                    return a.parent!=b.parent?a.parent<b.parent:a.b<b.b;});
                next.resize(L);}
            beam.swap(next); sizes[k+1]=beam.size();
            for(int r=0;r<int(beam.size());r++)hist[(k+1)*L+r]={beam[r].parent,beam[r].b};
        }
        Buf x(n);for(int r=0;r<sizes[n];r++){restore(x,n,r);if(rx.accept(p,x))return true;}
        return false;
    }
};
int attempt(Rx& r,const Projection& p,LM& f,LM& b,int L,int mode,const Buf& left,const Buf& right){
    if(r.q==64){r.exact(p);return 4;}
    Beam fw(p.n,L,false); if(fw.try_read(r,p,f,left))return 1;
    if(!mode)return 0;
    Beam bw(p.n,L,true); if(bw.try_read(r,p,b,right))return 2;
    if(mode<2)return 0;
    Buf x(p.n);
    for(int cut:{p.n/2,p.n/4,3*p.n/4}){
        if(cut<1||cut>=p.n)continue;
        vector<Buf> suffix(bw.sizes[p.n-cut],Buf(p.n));
        for(int j=0;j<int(suffix.size());j++)bw.restore(suffix[j],p.n-cut,j);
        for(int i=0;i<fw.sizes[cut];i++){
            fw.restore(x,cut,i);
            for(auto& z:suffix){
                bool ok=true;
                for(int j=cut;j<cut+p.w&&ok;j++){
                    B v=0; for(int u=max(0,j-p.w);u<=min(j,p.n-1);u++)
                        v^=p.val(u,j-u,u<cut?x[u]:z[u]);
                    ok=((v&mask(j,r.q))==r.y[j]);}
                if(ok){copy(z.begin()+cut,z.end(),x.begin()+cut);if(r.accept(p,x))return 3;}
            }
        }
    }
    return 0;
}
int main(int argc,char** argv){
 if(argc!=11&&argc!=13){
    cerr<<"s2 INPUT PRIME BLOCK W L SEED START8 STEP8 MODE LEARN [LOCAL_REF RADIUS]\n";return 1;}
 try{
    auto start=chrono::steady_clock::now();
    auto src=load(argv[1]),prime=load(argv[2]);
    int N=src.size(),Bsz=stoi(argv[3]),w=stoi(argv[4]),L=stoi(argv[5]);
    U seed=stoull(argv[6]);int q0=stoi(argv[7]),step=stoi(argv[8]),mode=stoi(argv[9]),learn=stoi(argv[10]);
    test(N>0&&N<=262144&&prime.size()<=150000&&Bsz>=16&&Bsz<=512&&w>=1&&w<=8&&L>0&&L<=512);
    test(q0>=8&&q0<=64&&q0%2==0&&step>=2&&step<=56&&step%2==0&&mode>=0&&mode<=2&&learn>=0&&learn<=2);
    checkBits=getenv("S2_CHECK")?stoi(getenv("S2_CHECK")):32;
    test(checkBits==24||checkBits==32);
    int M=(N+Bsz-1)/Bsz;
    int anchor=getenv("S2_ANCHOR")?stoi(getenv("S2_ANCHOR")):0;
    test(anchor>=0&&anchor<=255);
    auto at=[&](int i,int rate){return anchor&&i%anchor==0?64:rate;};
    Buf ref=argc==13?load(argv[11]):Buf{}; int radius=argc==13?stoi(argv[12]):0;
    Buf alt=getenv("S2_ALT")?load(getenv("S2_ALT")):Buf{};
    test(radius>=0&&radius<=128);
    Bits meta;meta.add(0x31503253,32);meta.add(N,32);meta.add(Bsz,16);meta.add(w,8);
    meta.add(q0,8);meta.add(step,8);meta.add(anchor,8);meta.add(checkBits==24,8);meta.add(0,8);meta.add(unsigned(seed),32);meta.add(unsigned(seed>>32),32);
    for(B b:digest(src))meta.add(b,8);
    test(meta.bytes.size()==56);
    vector<Tx> tx;vector<Rx> rx;
    auto proj=[&](int i){return Projection(min(Bsz,N-i*Bsz),w,seed^(0xd1b54a32d192ed03ULL*(i+1)));};
    for(int i=0;i<M;i++){auto p=proj(i);
        tx.emplace_back(Buf(src.begin()+i*Bsz,src.begin()+i*Bsz+p.n),p);rx.emplace_back(p);}
    size_t forward=meta.bytes.size(),back=0,rawbits=0;int rounds=0;
    vector<int> active(M);for(int i=0;i<M;i++)active[i]=i;
    LM f,b;
    if(!prime.empty()){f.learn(prime,false);if(mode)b.learn(prime,true);}
    int types[5]={},retried=0;vector<int> counts;
    for(int q=q0,prev=0;!active.empty();prev=q,q=min(64,q+step)){
        rounds++;test(rounds<=58);
        Bits wire;wire.add(rounds,32);
        for(auto i:active)tx[i].send(wire,prev,at(i,q),rx[i].n);
        if(rounds==1&&getenv("S2_TRACE")){
            Buf first=meta.bytes;first.insert(first.end(),wire.bytes.begin(),wire.bytes.end());
            cerr<<first.size()<<" ";
            for(B v:digest(first))cerr<<hex<<setfill('0')<<setw(2)<<int(v);
            cerr<<dec<<'\n';
        }
        forward+=wire.bytes.size();rawbits+=wire.pos-32-(prev?0:checkBits*M);wire.pos=0;
        test(wire.get(32)==unsigned(rounds));
        for(auto i:active)rx[i].receive(wire,at(i,q));
        if(!ref.empty()&&q<64)for(auto i:active)rx[i].align(proj(i),ref,alt,i*Bsz,radius);
        test((wire.pos+7)/8==wire.bytes.size());
        vector<int> todo=active;
        for(int pass=0;pass<((learn==2&&q<64)?2:1)&&!todo.empty();pass++){
            vector<int> solved,fail;
            vector<bool> known(M);
            for(int i=0;i<M;i++)known[i]=!rx[i].done.empty();
            for(auto i:todo){
                Buf left,right;
                if(learn&&i>0&&known[i-1]){auto& z=rx[i-1].done;left=Buf(z.end()-min(int(z.size()),O),z.end());}
                if(learn&&i+1<M&&known[i+1]){auto& z=rx[i+1].done;right=Buf(z.begin(),z.begin()+min(int(z.size()),O));reverse(right.begin(),right.end());}
                auto p=proj(i);
                int a=attempt(rx[i],p,f,b,L,mode,left,right);
                if(a){solved.push_back(i);types[a]++;retried+=pass;}else fail.push_back(i);
            }
            if(learn)for(int i:solved){
                f.learn(rx[i].done,false);if(mode)b.learn(rx[i].done,true);}
            todo.swap(fail);if(solved.empty())break;
        }
        Bits ack;ack.add(rounds,32);for(int i:active)ack.add(rx[i].done.empty(),1);
        back+=ack.bytes.size();ack.pos=0;test(ack.get(32)==unsigned(rounds));
        vector<int> more;for(int i:active)if(ack.get(1))more.push_back(i);
        counts.push_back(active.size()-more.size());active.swap(more);
    }
    Buf out;for(const auto& r:rx)out.insert(out.end(),r.done.begin(),r.done.end());
    // Receiver's global check is mandatory. The exact source comparison is an offline benchmark only.
    auto d=digest(out);bool verified=equal(d.begin(),d.end(),meta.bytes.begin()+24);
    const bool recovery=getenv("S2_REPAIR")&&string(getenv("S2_REPAIR"))=="1";
    bool initial=verified; int patches=0;int redo=0; size_t extraF=0,extraB=0;
    if(recovery&&!verified){
        // The comparison with the original remains an offline test only.
        // Request all missing high CRC bytes. The sender sees no decoded proposal.
        if(checkBits==24){
            extraB+=4; // HI24
            Bits high;high.add(1,32);
            for(int i=0;i<M;i++){
                const B* addr=src.data()+i*Bsz;
                high.add(unsigned(crc32(0,addr,rx[i].n))>>24,8);
            }
            extraF+=high.bytes.size();high.pos=32;
            Bits ask;ask.add(2,32);
            for(int i=0;i<M;i++){
                auto& a=rx[i].done;
                bool diff=(unsigned(crc32(0,a.data(),a.size()))>>24)!=high.get(8);
                ask.add(diff,1);
            }
            extraB+=ask.bytes.size();ask.pos=32;
            Buf reply(4);reply[0]=3;
            for(int i=0;i<M;i++)if(ask.get(1)){
                patches++;
                reply.insert(reply.end(),src.begin()+i*Bsz,src.begin()+i*Bsz+rx[i].n);
            }
            extraF+=reply.size();ask.pos=32;size_t ptr=4;
            for(int i=0;i<M;i++)if(ask.get(1)){
                copy_n(reply.begin()+ptr,rx[i].n,out.begin()+i*Bsz);ptr+=rx[i].n;
            }
            test(ptr==reply.size());d=digest(out);verified=equal(d.begin(),d.end(),meta.bytes.begin()+24);
        }
        if(!verified){
            redo=1;extraB+=4;Buf full=src;extraF+=4+full.size();out=full;
            d=digest(out);verified=equal(d.begin(),d.end(),meta.bytes.begin()+24);
        }
        extraB+=4; // final application acknowledgment
        forward+=extraF;back+=extraB;
    }
    bool eq=(src==out);double sec=chrono::duration<double>(chrono::steady_clock::now()-start).count();
    cout<<argv[1]<<','<<argv[2]<<','<<N<<','<<Bsz<<','<<w<<','<<L<<','<<seed<<','<<q0<<','<<step<<','<<mode<<','<<learn
        <<','<<M<<','<<rawbits<<','<<forward<<','<<back<<','<<rounds<<','<<types[1]<<','<<types[2]<<','<<types[3]<<','<<types[4]<<','<<retried
        <<','<<fixed<<setprecision(5)<<8.*(forward+back)/N<<','<<sec<<','<<verified<<','<<eq<<',';
    for(int a:counts)cout<<a<<'/';
    if(recovery)cout<<','<<initial<<','<<patches<<','<<redo<<','<<extraF<<','<<extraB;
    if(argc==13)cout<<','<<argv[11]<<','<<radius;
    cout<<'\n';return (eq&&verified)?0:2;
 }catch(const exception& e){cerr<<e.what()<<'\n';return 1;}
}
