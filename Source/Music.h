#pragma once
// Montuno library and chord recognition. Pure C++ (no JUCE), tested by Tools/test.cpp
#include <algorithm>
#include <array>
#include <initializer_list>
#include <cstdint>
#include <cstdio>
#include <random>
#include <string>
#include <vector>
namespace ps {
struct Step { uint8_t len=0,tones=0,vel=0; bool octave=false,left=false; }; // len 0 = rest; tones bits: root,3rd,5th,color,9th
struct Montuno { std::string id,name; int category=0; uint32_t rhythm=0; std::array<Step,32> s{}; };
inline const char* catName[6]={"Clasica","Romantica","Moderna","Dura","Puerto Rico","Cuba y Timba"};

inline int bits(uint32_t v){int n=0;for(;v;v&=v-1)++n;return n;}
inline std::vector<Montuno> buildLibrary(){
 std::vector<Montuno> lib;std::mt19937 r(1977);auto n=[&](int m){return int(r()%uint32_t(m));};auto pc=[&](int p){return n(100)<p;};
 while(lib.size()<300){
  Montuno m;m.category=int(lib.size()/50);const int c=m.category;
  // onset probabilities per 8th note of a 2-bar 2-3 phrase; off-beats carry the syncopation
  static const int base[16]={70,40,55,75,30,80,35,85, 55,70,40,80,30,75,45,85};
  static const int density[6]={0,-18,4,10,0,6};
  for(int e=0;e<16;++e)if(pc(base[e]+density[c]))m.rhythm|=1u<<(e*2);
  if(c==2||c==5)for(int k=0;k<(c==5?3:1);++k)m.rhythm|=1u<<(1+2*n(16)); // 16th pickups
  if(bits(m.rhythm)<7)continue;
  bool close=false;for(auto&q:lib)if(bits(q.rhythm^m.rhythm)<3){close=true;break;}
  if(close)continue;
  const int cell[4]={1+n(3),1+n(3),n(5),n(5)};int k=0;
  for(int i=0;i<32;++i){if(!(m.rhythm>>i&1))continue;
   int end=i+1;while(end<32&&!(m.rhythm>>end&1))++end;
   const bool off=(i%4)!=0; Step&st=m.s[i];
   st.len=uint8_t(std::min(end-i,c==1?6:c==3?2:4));
   st.octave=off?pc(70):pc(25);
   int t=st.octave?(pc(60)?0:cell[2]):cell[k%2];
   st.tones=uint8_t(1<<t); if(!st.octave&&pc(55))st.tones|=uint8_t(1<<((t+1+n(2))%(c>=2?5:4)));
   if(k%7==6)st.tones=uint8_t(1<<cell[3]);
   st.left=(i%16==6||i%16==12||(i%16==0&&pc(40)));
   st.vel=uint8_t((off?100:80)+(c==3?10:c==1?-14:0)+n(13));
   ++k;}
  char b[48];std::snprintf(b,sizeof b,"PS%03d",int(lib.size())+1);m.id=b;
  std::snprintf(b,sizeof b,"%03d  %s - Montuno %02d",int(lib.size())+1,catName[c],int(lib.size()%50)+1);m.name=b;
  lib.push_back(m);
 }
 return lib;
}

struct Chord { int root=0,quality=0,bass=0; };
struct Quality { const char* name; int third,fifth,color,ninth; uint16_t mask; };
constexpr uint16_t M(std::initializer_list<int> l){uint16_t m=0;for(int i:l)m|=uint16_t(1<<(i%12));return m;}
// color 12 = double the root, so plain triads get no added seventh
inline const Quality Q[]={
 {"",4,7,12,14,M({0,4,7})},{"m",3,7,12,14,M({0,3,7})},{"7",4,7,10,14,M({0,4,7,10})},{"maj7",4,7,11,14,M({0,4,7,11})},
 {"m7",3,7,10,14,M({0,3,7,10})},{"6",4,7,9,14,M({0,4,7,9})},{"m6",3,7,9,14,M({0,3,7,9})},{"9",4,7,10,14,M({0,4,7,10,2})},
 {"maj9",4,7,11,14,M({0,4,7,11,2})},{"m9",3,7,10,14,M({0,3,7,10,2})},{"13",4,9,10,14,M({0,4,10,9})},{"7b9",4,7,10,13,M({0,4,7,10,1})},
 {"7#9",4,7,10,15,M({0,4,7,10,3})},{"7#5",4,8,10,14,M({0,4,8,10})},{"dim",3,6,12,12,M({0,3,6})},{"dim7",3,6,9,12,M({0,3,6,9})},
 {"m7b5",3,6,10,12,M({0,3,6,10})},{"aug",4,8,12,14,M({0,4,8})},{"sus2",2,7,12,14,M({0,2,7})},{"sus4",5,7,12,14,M({0,5,7})},
 {"7sus4",5,7,10,14,M({0,5,7,10})},{"add9",4,7,12,14,M({0,4,7,2})}};
constexpr int kQ=int(sizeof(Q)/sizeof(Q[0]));

// pcs: 12-bit set of held pitch classes; bass: pitch class of lowest note.
// fallback: quality used when the notes do not settle major or minor.
inline Chord detect(uint16_t pcs,int bass,int fallback){
 Chord best{bass,fallback,bass};int score=-999;
 if(bits(pcs)<2)return best;
 for(int root=0;root<12;++root){if(!(pcs>>root&1))continue;
  uint16_t rel=uint16_t(((pcs>>root)|(pcs<<(12-root)))&0xfff);
  for(int q=0;q<kQ;++q){
   int hit=bits(rel&Q[q].mask),extra=bits(rel&~Q[q].mask),miss=bits(Q[q].mask&~rel);
   int s=hit*10-extra*12-miss*7+(root==bass?5:0);
   if(s>score){score=s;best={root,q,bass};}}}
 if(bits(pcs)==2){int iv=0;for(int i=1;i<12;++i)if(pcs>>((bass+i)%12)&1)iv=i;
  best={bass,iv==3?1:iv==4?0:fallback,bass};}
 return best;
}
}
