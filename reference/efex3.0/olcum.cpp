// Tek iş parçacığı, süre ölçümü ve aynı veride bileşen karşılaştırması.
#define EFEX_BENCH
#include "cm7.cpp"
#include <chrono>
#include <iomanip>
#include <zstd.h>
using Clock=std::chrono::steady_clock;

template<class Encoder, class Decoder>
void measure(const char* name, const Bytes& x, Encoder pack, Decoder unpack) {
    vector<double> enc, dec;
    size_t n=0;
    for(int i=0; i<10; i++){
        const auto a=Clock::now();
        auto y=pack(x);
        const auto b=Clock::now();
        auto v=unpack(y,x.size());
        const auto c=Clock::now();
        if(v!=x) throw runtime_error("Gidiş dönüş hatası");
        n=y.size();
        if(i>0) {
            enc.push_back(chrono::duration<double,milli>(b-a).count());
            dec.push_back(chrono::duration<double,milli>(c-b).count());
        }
    }
    sort(enc.begin(),enc.end());
    sort(dec.begin(),dec.end());
    cout<<name<<" "<<n<<" "<<enc[4]<<" "<<dec[4]<<" "
        <<(x.size()/1000.0)/enc[4]<<" "<<(x.size()/1000.0)/dec[4]<<"\n";
}
int main() {
    Bytes x(limit+1);
    cin.read(reinterpret_cast<char*>(x.data()),streamsize(x.size()));
    x.resize(size_t(cin.gcount()));
    if(x.empty() || x.size()>limit) return 1;
    cout<<fixed<<setprecision(4);
    cout<<"N "<<x.size()<<" zstd "<<ZSTD_versionString()<<" slot "<<sizeof(Record)<<"\n";
    cout<<"method bytes enc_ms dec_ms enc_MB/s dec_MB/s\n";
    measure("zstd-19", x, [](const Bytes& b){
        Bytes y(ZSTD_compressBound(b.size()));
        auto n=ZSTD_compress(y.data(),y.size(),b.data(),b.size(),19);
        if(ZSTD_isError(n)) throw runtime_error("zstd");
        y.resize(n); return y;
    }, [](const Bytes& y, size_t n) {
        Bytes x(n);
        if(ZSTD_decompress(x.data(),n,y.data(),y.size())!=n) throw runtime_error("zstd");
        return x;
    });
    measure("CM7-fixed", x, [](const Bytes& b){return run<true,7,false>(b,b.size());},
            run<false,7,false>);
    measure("CM4", x, [](const Bytes& b){return run<true,4>(b,b.size());}, run<false,4>);
    measure("CM7", x, [](const Bytes& b){return run<true>(b,b.size());}, run<false>);
}
