#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <BinaryData.h>
#include "Music.h"
using namespace juce;
using APVTS=AudioProcessorValueTreeState;
static APVTS::ParameterLayout layout(){
 APVTS::ParameterLayout l;
 auto f=[&](String id,float lo,float hi,float d){l.add(std::make_unique<AudioParameterFloat>(ParameterID{id,1},id,NormalisableRange<float>(lo,hi),d));};
 auto c=[&](const char* id,StringArray s,int d){l.add(std::make_unique<AudioParameterChoice>(ParameterID{id,1},id,s,d));};
 auto b=[&](const char* id,bool d){l.add(std::make_unique<AudioParameterBool>(ParameterID{id,1},id,d));};
 f("master",-60,12,0);f("pan",-1,1,0);for(int i=0;i<10;++i)f("eq"+String(i),-12,12,0);
 f("thr",-60,0,-18);f("ratio",1,20,4);f("att",0.1f,100,10);f("rel",10,1000,100);
 f("revMix",0,1,.35f);f("decay",0.2f,6,2.5f);f("dlyMix",0,1,.25f);f("fb",0,.9f,.35f);
 f("bpm",60,240,120);f("swing",0,1,0);f("intensity",0,1,.5f);
 c("revType",{"Room","Hall","Church","Studio","Plate"},2);c("dlyType",{"1/4 Note","1/8 Note","Dotted","Stereo"},1);
 c("mode",{"Montuno Latch","Montuno Hold","One-Shot","Piano Normal"},0);
 c("trans",{"Inmediato","Proximo pulso","Proximo compas","Proxima frase"},1);
 c("single",{"1 nota: Mayor","1 nota: Menor","1 nota: Ultimo","1 nota: 7","1 nota: m7","1 nota: maj7"},0);
 c("var",{"Principal","Variacion A","Variacion B","Fill","Intro","Final"},0);
 c("piano",{"Classic Salsa Grand","Bright Salsa","Warm Vintage","Modern Latin","Powerful Live","Romantic"},0);
 b("sync",true);b("revOn",true);b("dlyOn",false);b("panOn",true);
 return l;
}

// Loads <note>v<layer>.wav or .flac (Salamander naming, e.g. C4v8, D#3v12). Message thread only.
struct Samples{
 struct S{AudioBuffer<float> b;double sr;int note,layer;};
 std::vector<std::unique_ptr<S>> all;int maxLayer=1;
 void load(const File& dir){
  AudioFormatManager fm;fm.registerBasicFormats();
  for(auto&file:dir.findChildFiles(File::findFiles,true,"*.wav;*.flac")){
   auto nm=file.getFileNameWithoutExtension();const int v=nm.lastIndexOfChar('v');if(v<2)continue;
   static const int pcs[7]={9,11,0,2,4,5,7};const int letter=(int)nm[0]-'A';if(letter<0||letter>6)continue;
   const bool sharp=nm[1]=='#';const int note=12*(nm.substring(sharp?2:1,v).getIntValue()+1)+pcs[letter]+(sharp?1:0);
   std::unique_ptr<AudioFormatReader> r(fm.createReaderFor(file));if(!r)continue;
   auto s=std::make_unique<S>();s->sr=r->sampleRate;s->note=note;s->layer=nm.substring(v+1).getIntValue();
   const int len=(int)jmin<int64>(r->lengthInSamples,(int64)(r->sampleRate*12));
   s->b.setSize(2,len);r->read(&s->b,0,len,0,true,true);maxLayer=jmax(maxLayer,s->layer);all.push_back(std::move(s));}
 }
 const S* find(int note,int vel)const{const S* best=nullptr;int score=1<<30;const int want=1+vel*(maxLayer-1)/127;
  for(auto&s:all){const int d=std::abs(s->note-note)*100+std::abs(s->layer-want);if(d<score){score=d;best=s.get();}}return best;}
};

struct Proc:AudioProcessor{
 APVTS apvts{*this,nullptr,"state",layout()};
 const std::vector<ps::Montuno> lib=ps::buildLibrary();Samples samples;MidiKeyboardState keys;
 std::atomic<int> selected{0},chordCode{-1},cmd{0};std::atomic<bool> fav[300]{};std::atomic<float> level[2]{};
 struct Voice{const Samples::S* s=nullptr;double pos=0,rate=1,off=1e18;float g=0,env=1;int note=0;bool pattern=false,released=false,sustained=false;} voice[96];
 bool held[128]{},pedal=false,running=false,paused=false;
 ps::Chord chord,pending;bool hasChord=false,hasPending=false;int detectIn=-1,step=0;double beat=0,start=0,sr=44100;
 dsp::ProcessorDuplicator<dsp::IIR::Filter<float>,dsp::IIR::Coefficients<float>> eq[12];
 dsp::Compressor<float> comp;dsp::Reverb rev;dsp::DelayLine<float> dly{768000};
 Proc():AudioProcessor(BusesProperties().withOutput("Out",AudioChannelSet::stereo(),true)){
  samples.load(File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("PianoSalsero/Samples"));}
 float v(const String&id)const{return apvts.getRawParameterValue(id)->load();}
 void prepareToPlay(double s,int n)override{sr=s;dsp::ProcessSpec p{s,(uint32)n,2};
  for(auto&e:eq){*e.state=dsp::IIR::ArrayCoefficients<float>::makePeakFilter(s,1000,1,1);e.prepare(p);}
  comp.prepare(p);rev.prepare(p);dly.prepare(p);keys.reset();panic();}
 void releaseResources()override{}
 void release(bool patternOnly){for(auto&x:voice)if(x.s&&(x.pattern||!patternOnly))x.released=true;}
 void panic(){release(false);running=paused=hasChord=hasPending=false;pedal=false;detectIn=-1;std::fill(std::begin(held),std::end(held),false);}
 void play(int note,int vel,bool pattern,double off){
  const auto* s=samples.find(note,vel);if(!s)return;
  Voice* x=&voice[0];for(auto&c:voice){if(!c.s){x=&c;break;}if(c.env<x->env)x=&c;}
  const float g=vel/127.f;*x={s,0,std::pow(2.0,(note-s->note)/12.0)*s->sr/sr,off,0.25f+0.75f*g*g,1,note,pattern,false,false};
 }
 void apply(ps::Chord c){release(true);chord=c;hasChord=true;hasPending=false;chordCode=c.root+12*c.quality+1000*c.bass;}
 void detectNow(){
  uint16 p=0;int low=-1;for(int i=36;i<128;++i)if(held[i]){p|=uint16(1<<(i%12));if(low<0)low=i;}
  if(low<0)return;
  static const int fixed[6]={0,1,0,2,4,3};const int m=(int)v("single");
  const auto c=ps::detect(p,low%12,(m==2&&hasChord)?chord.quality:fixed[m]);
  if(!running){apply(c);running=true;paused=false;start=beat;step=0;}
  else if((int)v("trans")==0)apply(c);else{pending=c;hasPending=true;}
 }
 void playStep(){
  const int var=(int)v("var"),i=step%32;const float intensity=v("intensity");
  auto st=lib[(size_t)selected.load()].s[(size_t)i];
  if(var==3&&i>=24){st={1,uint8_t(1<<((i-24)%4)),uint8_t(75+(i-24)*6),i>=28,false};}   // fill
  if(!st.len)return;
  if(var==4&&i<16){if(!st.octave)return;}                                             // intro
  if(var==5&&i>0){return;}
  if(var==2&&(st.tones&1)&&i>=16)st.tones=uint8_t((st.tones&~1)|8);                    // B: color tones
  const auto&q=ps::Q[chord.quality];const int iv[5]={0,q.third,q.fifth,q.color,q.ninth};
  const int vel=jlimit(1,127,int(st.vel*(0.7f+0.6f*intensity)));
  const double off=beat+st.len*0.25*0.9;
  for(int t=0;t<5;++t){if(!(st.tones>>t&1))continue;
   const int note=60+(chord.root+iv[t])%12;play(note,vel,true,off);
   if(st.octave||(var==1&&i>=16))play(note+12,vel-8,true,off);}
  if(st.left||var==5){play(36+chord.bass,vel-6,true,var==5?beat+2:off);play(48+chord.bass,vel-10,true,var==5?beat+2:off);}
  if(var==5){play(60+(chord.root+q.third)%12,vel,true,beat+2);play(60+(chord.root+q.fifth)%12,vel,true,beat+2);}
 }
 void midiIn(const MidiMessage&m){
  const int n=m.getNoteNumber();const bool normal=(int)v("mode")==3;
  if(m.isNoteOn()){
   if(!normal&&n>=24&&n<30){auto*p=apvts.getParameter("var");p->setValueNotifyingHost(p->convertTo0to1(float(n-24)));return;}
   held[n]=true;if(normal||n<36)play(n,m.getVelocity(),false,1e18);else detectIn=int(sr*0.03);}
  else if(m.isNoteOff()){held[n]=false;
   for(auto&x:voice)if(x.s&&!x.pattern&&x.note==n){if(pedal)x.sustained=true;else x.released=true;}
   if(!normal&&(int)v("mode")==1&&!std::any_of(held+36,held+128,[](bool b){return b;})){running=false;detectIn=-1;release(true);}}
  else if(m.isSustainPedalOn())pedal=true;
  else if(m.isSustainPedalOff()){pedal=false;for(auto&x:voice)if(x.sustained)x.released=true;}
  else if(m.isController()&&m.getControllerNumber()==1){auto*p=apvts.getParameter("intensity");p->setValueNotifyingHost(m.getControllerValue()/127.f);}
  else if(m.isProgramChange())selected=(selected.load()/128*128+m.getProgramChangeNumber())%300;
  else if(m.isAllNotesOff()||m.isAllSoundOff())panic();
 }
 void processBlock(AudioBuffer<float>&buf,MidiBuffer&midi)override{
  ScopedNoDenormals nd;const int N=buf.getNumSamples();buf.clear();keys.processNextMidiBuffer(midi,0,N,true);
  double bpm=v("bpm");
  if(v("sync")>0.5f)if(auto*ph=getPlayHead())if(auto pos=ph->getPosition()){
   if(auto b=pos->getBpm())bpm=*b;
   if(pos->getIsPlaying())if(auto q=pos->getPpqPosition()){
    if(std::abs(*q-beat)>0.1){release(true);start=std::floor(*q/4)*4;step=jmax(0,(int)std::ceil((*q-start)*4));}beat=*q;}}
  switch(cmd.exchange(0)){ // 1 play, 2 pause, 3 stop
   case 1:if(!paused){step=0;start=beat;}else start=beat-step*0.25;if(!hasChord)apply({0,0,0});running=true;paused=false;break;
   case 2:if(running){running=false;paused=true;release(true);}break;
   case 3:panic();break;}
  if((int)v("mode")==3&&running){running=false;release(true);}
  const double inc=bpm/60/sr;const float swing=v("swing")*0.33f;const int trans=(int)v("trans");
  auto it=midi.begin();
  for(int i=0;i<N;++i){
   for(;it!=midi.end()&&(*it).samplePosition<=i;++it)midiIn((*it).getMessage());
   if(detectIn>=0&&detectIn--==0)detectNow();
   if(running){
    const double at=start+step*0.25+((step&1)?swing*0.25:0);
    if(beat>=at){
     if(hasPending&&(trans==1?step%4==0:trans==2?step%16==0:step%32==0))apply(pending);
     playStep();++step;
     if(((int)v("mode")==2&&step>=32)||((int)v("var")==5&&step%32==1))running=false;}
   }
   for(auto&x:voice){if(!x.s)continue;const int p=(int)x.pos;
    if(x.pattern&&beat>=x.off)x.released=true;
    if(x.released)x.env*=float(1.0-1.0/(0.04*sr));
    if(p+1>=x.s->b.getNumSamples()||x.env<0.001f){x.s=nullptr;continue;}
    const float fr=float(x.pos-p);
    for(int c=0;c<2;++c){const float*d=x.s->b.getReadPointer(c);buf.addSample(c,i,(d[p]+fr*(d[p+1]-d[p]))*x.g*x.env*0.5f);}
    x.pos+=x.rate;}
   beat+=inc;
  }
  dsp::AudioBlock<float> block(buf);dsp::ProcessContextReplacing<float> ctx(block);
  static const float hz[10]={31,62,125,250,500,1000,2000,4000,8000,16000};
  static const float tone[6][2]={{0,0},{-1,5},{3,-4},{0,3},{2,4},{2,-2}};const int ch=(int)v("piano");
  for(int i=0;i<12;++i){
   const float f=i<10?hz[i]:(i==10?200.f:4500.f),db=i<10?v("eq"+String(i)):tone[ch][i-10];
   *eq[i].state=dsp::IIR::ArrayCoefficients<float>::makePeakFilter(sr,jmin((double)f,sr*0.45),i<10?1.4f:0.7f,Decibels::decibelsToGain(db));eq[i].process(ctx);}
  comp.setThreshold(v("thr"));comp.setRatio(v("ratio"));comp.setAttack(v("att"));comp.setRelease(v("rel"));comp.process(ctx);
  if(v("dlyOn")>0.5f){const int t=(int)v("dlyType");const double b=t==0?1:t==2?0.75:0.5;const float mix=v("dlyMix"),fb=v("fb");
   for(int c=0;c<2;++c){float*d=buf.getWritePointer(c);const float len=float(jmin(767000.0,b*60/bpm*sr*((t==3&&c)?1.5:1)));
    for(int i=0;i<N;++i){const float w=dly.popSample(c,len);dly.pushSample(c,d[i]+w*fb);d[i]+=w*mix;}}}
  if(v("revOn")>0.5f){static const float size[5]={.35f,.7f,.9f,.25f,.55f};const float mix=v("revMix");
   rev.setParameters({jlimit(0.f,.98f,size[(int)v("revType")]+(v("decay")-2.5f)*.08f),.4f,mix*.4f,1-mix*.5f,1,0});rev.process(ctx);}
  buf.applyGain(Decibels::decibelsToGain(v("master")));
  if(v("panOn")>0.5f){const float p=v("pan");buf.applyGain(0,0,N,jmin(1.f,1-p));buf.applyGain(1,0,N,jmin(1.f,1+p));}
  for(int c=0;c<2;++c)level[c]=buf.getMagnitude(c,0,N);
 }
 void getStateInformation(MemoryBlock&d)override{auto x=apvts.copyState().createXml();String f;for(auto&b:fav)f<<(b?"1":"0");
  x->setAttribute("selected",selected.load());x->setAttribute("fav",f);copyXmlToBinary(*x,d);}
 void setStateInformation(const void*d,int n)override{if(auto x=getXmlFromBinary(d,n)){
  selected=jlimit(0,299,x->getIntAttribute("selected"));auto f=x->getStringAttribute("fav");for(int i=0;i<300;++i)fav[i]=f[i]=='1';
  apvts.replaceState(ValueTree::fromXml(*x));}}
 AudioProcessorEditor* createEditor()override;bool hasEditor()const override{return true;}
 const String getName()const override{return "Piano Salsero";}
 bool acceptsMidi()const override{return true;}bool producesMidi()const override{return false;}
 double getTailLengthSeconds()const override{return 6;}
 int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}
 const String getProgramName(int)override{return {};}void changeProgramName(int,const String&)override{}
};
#include "Editor.h"
AudioProcessorEditor* Proc::createEditor(){return new Editor(*this);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Proc();}
