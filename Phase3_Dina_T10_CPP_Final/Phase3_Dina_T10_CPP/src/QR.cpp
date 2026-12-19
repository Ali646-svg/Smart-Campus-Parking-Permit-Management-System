#include "QR.h"
#include "Services.h"
#include <algorithm>
#include <array>
#include <cstdint>
namespace campus {
static unsigned char multiply(unsigned char a,unsigned char b) {
    unsigned result=0,x=a,y=b;while(y){if(y&1)result^=x;y>>=1;x<<=1;if(x&256)x^=0x11D;}return static_cast<unsigned char>(result);
}
std::vector<std::vector<int>> qrMatrix(const Text& s) {
    const Text alphabet="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:";
    if(s.empty()||s.size()>25)throw RuleError("QR credential exceeds version 1-L capacity.");
    std::vector<int> bits;auto append=[&](unsigned value,int width){for(int i=width-1;i>=0;--i)bits.push_back((value>>i)&1);};
    append(2,4);append(static_cast<unsigned>(s.size()),9);
    for(size_t i=0;i<s.size();i+=2){
        auto a=alphabet.find(s[i]);if(a==Text::npos)throw RuleError("Unsupported QR character.");
        if(i+1<s.size()){auto b=alphabet.find(s[i+1]);if(b==Text::npos)throw RuleError("Unsupported QR character.");append(static_cast<unsigned>(a*45+b),11);}
        else append(static_cast<unsigned>(a),6);
    }
    append(0,std::min(4,152-static_cast<int>(bits.size())));while(bits.size()%8)bits.push_back(0);
    std::vector<unsigned char> data;for(size_t i=0;i<bits.size();i+=8){int x=0;for(size_t j=0;j<8;++j)x=x*2+bits[i+j];data.push_back(static_cast<unsigned char>(x));}
    for(bool pad=true;data.size()<19;pad=!pad)data.push_back(pad?0xEC:0x11);
    // Reed-Solomon generator polynomial with 7 error-correction codewords.
    std::vector<unsigned char> gen={1};unsigned char root=1;
    for(int i=0;i<7;++i){std::vector<unsigned char> next(gen.size()+1);for(size_t j=0;j<gen.size();++j){next[j]^=gen[j];next[j+1]^=multiply(gen[j],root);}gen=next;root=multiply(root,2);}
    auto rem=data;rem.resize(26,0);
    for(size_t i=0;i<19;++i){unsigned char factor=rem[i];for(size_t j=0;j<gen.size();++j)rem[i+j]^=multiply(gen[j],factor);}
    data.insert(data.end(),rem.begin()+19,rem.end());
    constexpr int n=21;
    std::vector<std::vector<int>> m(n,std::vector<int>(n,-1));
    auto set=[&](int x,int y,bool dark){if(x>=0&&x<n&&y>=0&&y<n)m[y][x]=dark?1:0;};
    for(int i=0;i<n;++i){set(6,i,i%2==0);set(i,6,i%2==0);}
    auto finder=[&](int cx,int cy){for(int dy=-4;dy<=4;++dy)for(int dx=-4;dx<=4;++dx){int dist=std::max(std::abs(dx),std::abs(dy));set(cx+dx,cy+dy,dist!=2&&dist!=4);}};
    finder(3,3);finder(17,3);finder(3,17);
    const unsigned format=0x77C4; // error correction L, mask pattern 0
    auto f=[&](int i){return ((format>>i)&1)!=0;};
    for(int i=0;i<=5;++i)set(8,i,f(i));
    set(8,7,f(6));set(8,8,f(7));set(7,8,f(8));
    for(int i=9;i<15;++i)set(14-i,8,f(i));
    for(int i=0;i<8;++i)set(n-1-i,8,f(i));
    for(int i=8;i<15;++i)set(8,n-15+i,f(i));
    set(8,n-8,true);
    size_t bit=0;bool up=true;
    for(int right=n-1;right>=1;right-=2){
        if(right==6)right=5;
        for(int v=0;v<n;++v){int y=up?n-1-v:v;for(int j=0;j<2;++j){int x=right-j;if(m[y][x]!=-1)continue;
            int val=bit<data.size()*8?((data[bit/8]>>(7-bit%8))&1):0;++bit;
            m[y][x]=val^((x+y)%2==0);
        }}up=!up;
    }
    if(bit!=208)throw std::runtime_error("QR data placement error.");
    return m;
}
Text qrDataURI(const Text& credential) {
    auto m=qrMatrix(credential);constexpr int scale=5,quiet=4,w=145,h=145,row=(w*3+3)&~3;
    std::vector<unsigned char> b;auto le=[&](unsigned v,int count){for(int i=0;i<count;++i)b.push_back(static_cast<unsigned char>(v>>(8*i)));};
    b.push_back('B');b.push_back('M');le(54+row*h,4);le(0,4);le(54,4);le(40,4);le(w,4);le(h,4);le(1,2);le(24,2);le(0,4);le(row*h,4);le(2835,4);le(2835,4);le(0,4);le(0,4);
    for(int y=h-1;y>=0;--y){for(int x=0;x<w;++x){int mx=x/scale-quiet,my=y/scale-quiet;bool dark=mx>=0&&my>=0&&mx<21&&my<21&&m[my][mx]==1;unsigned char v=dark?0:255;b.insert(b.end(),3,v);}for(int p=w*3;p<row;++p)b.push_back(0);}
    return "data:image/bmp;base64,"+encodeBase64(b);
}
}
