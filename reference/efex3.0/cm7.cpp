// EFEX 3 CM7 referans deneyi. Yalnızca ham veriyi kodlar ve kendi çıktısını sınar.
// C++20 ve GMP. Harici arşiv veya şifreli veri ayrıştırmaz.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <gmp.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
using namespace std;
using Bytes = vector<uint8_t>;
using Word = uint64_t;
constexpr size_t limit = 1u<<20;
struct Record { Word h = 0; uint8_t pre = 0, c0 = 0, c1 = 0; };
struct Maps {
    array<int,256> l;
    array<int,6145> p;
    static int lg(unsigned n) {
        mpz_t b;
        mpz_init(b);
        mpz_ui_pow_ui(b,n,256);
        int v = int(mpz_sizeinbase(b,2))-1;
        mpz_clear(b);
        return v;
    }
    Maps(){
        for(int i=0;i<256;i++) l[i]=lg(2*i+1);
        array<int,4094> t;
        for (int k=1;k<=4094;k++) t[k-1]=lg(2*k+1)-lg(8191-2*k);
        for (int j=-3072;j<=3072;j++)
            p[j+3072]=1+int(upper_bound(t.begin(),t.end(),j)-t.begin());
    }
};
static const Maps lut;
template<bool encode, int count=7, bool learn=true>
Bytes run(const Bytes& in, size_t n) {
    if (n>limit || (encode && n!=in.size())) throw runtime_error("Boyut");
    constexpr int depths[]={0,1,2,3,4,6,8};
    array<vector<Record>,7> table;
    array<int,7> w;
    w.fill(600);
    for(int j=0;j<count;j++) table[j].resize(j==0?256:j==1?65536:262144);
    Bytes out;
    Word history=0;
    uint32_t lo=0, hi=UINT32_MAX, tag=0;
    size_t pos=0;
    auto read=[&](){
        if(pos==in.size()) throw runtime_error("Erken son");
        tag=(tag<<8)|in[pos++];
    };
    if constexpr(!encode) for(int k=0;k<4;k++) read();
    for(size_t i=0;i<n;i++){
        unsigned pre=1;
        for(int k=7;k>=0;k--){
            Record *cell[7];
            int z[7], sum=0;
            for(int j=0;j<count;j++){
                Word d=depths[j], h=d==8?history:history&((Word(1)<<(8*d))-1);
                Word idx=j<2?(h<<8)+pre:
                    (h*0x9e3779b97f4a7c15ULL+pre*0xd6e8feb86659fd93ULL)>>46;
                auto& s=table[j][idx];
                if(s.pre!=pre || s.h!=h) s=Record{h,uint8_t(pre),0,0};
                cell[j]=&s;
                z[j]=lut.l[s.c1]-lut.l[s.c0];
                sum+=z[j]*w[j];
            }
            int q=lut.p[3072+clamp(sum>>12,-3072,3072)];
            uint32_t mid=lo+uint32_t((Word(hi-lo)*q)>>12);
            unsigned bit;
            if constexpr(encode) bit=(in[i]>>k)&1u;
            else bit=(tag<=mid);
            if(bit) hi=mid; else lo=mid+1;
            while((lo>>24)==(hi>>24)){
                if constexpr(encode) out.push_back(uint8_t(hi>>24));
                else read();
                lo<<=8; hi=(hi<<8)|255;
            }
            for(int j=0;j<count;j++){
                auto& s=*cell[j];
                int a=s.c0+(bit==0), b=s.c1+(bit==1);
                if(max(a,b)==256){a=(a+1)/2; b=(b+1)/2;}
                s.c0=uint8_t(a); s.c1=uint8_t(b);
                int grad=(int(bit)*4096-q)*z[j];
                if constexpr(learn) w[j]=clamp(w[j]+((grad+8192)>>14),-32768,32768);
            }
            pre=(pre<<1)|bit;
        }
        history=(history<<8)|uint8_t(pre);
        if constexpr(!encode) out.push_back(uint8_t(pre));
    }
    if constexpr(encode) for(int i=24;i>=0;i-=8) out.push_back(uint8_t(lo>>i));
    else if(tag!=lo || pos!=in.size()) throw runtime_error("Sonlandırma");
    return out;
}
#ifndef EFEX_BENCH
int main(){
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    try{
        Bytes x(limit+1);
        cin.read(reinterpret_cast<char*>(x.data()),streamsize(x.size()));
        if(cin.bad()) throw runtime_error("Girdi");
        x.resize(size_t(cin.gcount()));
        auto a=run<true>(x,x.size());
        if(run<false>(a,x.size())!=x) throw runtime_error("Eşleşmedi");
        cout.write(reinterpret_cast<const char*>(a.data()),streamsize(a.size()));
        return cout?0:1;
    }catch(const exception& ex){
        cerr<<ex.what()<<"\n";
        return 1;
    }
}
#endif
