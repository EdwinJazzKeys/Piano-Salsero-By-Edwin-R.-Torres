#include "../Source/Music.h"
#include <cassert>
#include <cstdlib>
#include <fstream>
#include <initializer_list>
#include <set>
#include <string>
using namespace ps;
static void check(std::initializer_list<int> notes,const std::string&want){
 uint16_t p=0;for(int n:notes)p|=1<<(n%12);auto c=detect(p,*notes.begin()%12,0);
 static const char* N[12]={"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"};
 std::string got=std::string(N[c.root])+Q[c.quality].name+(c.bass!=c.root?std::string("/")+N[c.bass]:"");
 if(got!=want){std::printf("FAIL want %s got %s\n",want.c_str(),got.c_str());std::exit(1);}
}
int main(){
 check({60,64,67},"C");check({62,65,69},"Dm");check({67,71,74},"G");check({57,60,64},"Am");
 check({64,67,72},"C/E");check({55,59,62,65},"G7");check({60,64,67,71},"Cmaj7");check({57,60,64,67},"Am7");
 check({60,64,67,69},"C6");check({59,62,65,69},"Bm7b5");check({59,62,65,68},"Bdim7");check({60,65,67},"Csus4");check({55,59,62,65,68},"G7b9");
 auto lib=buildLibrary();std::set<uint32_t> rh;int mind=99;
 for(size_t i=0;i<lib.size();++i){rh.insert(lib[i].rhythm);for(size_t j=0;j<i;++j)mind=std::min(mind,bits(lib[i].rhythm^lib[j].rhythm));}
 std::ofstream f("montunos.csv");f<<"id,step,length,tones,octave,left,velocity\n";
 for(auto&m:lib)for(int i=0;i<32;++i)if(m.s[i].len)f<<m.id<<','<<i<<','<<int(m.s[i].len)<<','<<int(m.s[i].tones)<<','<<m.s[i].octave<<','<<m.s[i].left<<','<<int(m.s[i].vel)<<'\n';
 std::printf("chord tests passed; montunos=%zu distinctRhythms=%zu minDifference=%d\n",lib.size(),rh.size(),mind);
}
