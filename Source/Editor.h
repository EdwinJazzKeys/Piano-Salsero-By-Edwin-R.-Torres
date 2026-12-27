#pragma once
// Reference image as background (1672x941); live controls at its pixel coordinates.
static const char* collections[24]={"La India","Victor Manuelle","Hector Lavoe","Richie Ray","Bobby Cruz","Marc Anthony",
 "Willie Colon","Oscar D'Leon","El Gran Combo","Gilberto Santa Rosa","Jerry Rivera","Tito Nieves","Frankie Ruiz","Eddie Santiago",
 "Ismael Rivera","Celia Cruz","Ruben Blades","Cheo Feliciano","Ismael Miranda","Salsa Contemporanea","Salsa Clasica",
 "Salsa de Puerto Rico","Salsa de Colombia","Cuba y Timba"};
struct Look:LookAndFeel_V4{
 Look(){setColour(ComboBox::backgroundColourId,Colours::black);setColour(TextButton::buttonColourId,Colours::black);}
 void drawRotarySlider(Graphics&g,int x,int y,int w,int h,float p,float a,float b,Slider&)override{
  auto r=Rectangle<int>(x,y,w,h).toFloat().reduced(2);auto c=r.getCentre();const float rad=jmin(r.getWidth(),r.getHeight())/2,an=a+p*(b-a);
  g.setGradientFill(ColourGradient(Colours::white,c.x-rad,c.y-rad,Colour(0xff55585e),c.x+rad,c.y+rad,false));
  g.fillEllipse(c.x-rad,c.y-rad,2*rad,2*rad);g.setColour(Colours::black);
  g.drawLine({c.getPointOnCircumference(rad*.35f,an),c.getPointOnCircumference(rad*.9f,an)},4);}
};
struct Editor:AudioProcessorEditor,ListBoxModel,Timer{
 Proc&p;Look look;Image art=ImageCache::getFromMemory(BinaryData::interface_png,BinaryData::interface_pngSize);
 struct Back:Component{Editor&e;Back(Editor&x):e(x){}void paint(Graphics&g)override{e.draw(g);}};
 Component root;Back back{*this};ListBox list{"presets",this};TextEditor search;ComboBox filter;
 MidiKeyboardComponent kb{p.keys,MidiKeyboardComponent::horizontalKeyboard};
 OwnedArray<Slider> sliders;OwnedArray<TextButton> buttons;OwnedArray<ComboBox> boxes;
 OwnedArray<APVTS::SliderAttachment> sa;OwnedArray<APVTS::ButtonAttachment> ba;OwnedArray<APVTS::ComboBoxAttachment> ca;
 std::vector<int> rows;double lastTap=0;
 void slider(const String&id,Rectangle<int> r,Slider::SliderStyle st){auto*s=sliders.add(new Slider(st,Slider::NoTextBox));
  root.addAndMakeVisible(s);s->setBounds(r);s->setPopupDisplayEnabled(true,true,this);sa.add(new APVTS::SliderAttachment(p.apvts,id,*s));}
 TextButton* button(const String&t,Rectangle<int> r,std::function<void()> f={}){auto*b=buttons.add(new TextButton(t));
  root.addAndMakeVisible(b);b->setBounds(r);b->onClick=f;return b;}
 void toggle(const char*id,const String&t,Rectangle<int> r){auto*b=button(t,r);b->setClickingTogglesState(true);
  b->setColour(TextButton::buttonOnColourId,Colours::green);ba.add(new APVTS::ButtonAttachment(p.apvts,id,*b));}
 void combo(const char*id,Rectangle<int> r){auto*c=boxes.add(new ComboBox);c->addItemList(p.apvts.getParameter(id)->getAllValueStrings(),1);
  root.addAndMakeVisible(c);c->setBounds(r);ca.add(new APVTS::ComboBoxAttachment(p.apvts,id,*c));}
 String label(int i){return String(p.fav[i]?"* ":"")+String(p.lib[(size_t)i].name);}
 void refilter(){rows.clear();const int f=filter.getSelectedId();
  for(int i=0;i<300;++i){bool ok=f<=1||(f==2&&p.fav[i])||(f>=10&&f<16&&i/50==f-10)||(f>=20&&i%24==f-20);
   if(ok&&(search.isEmpty()||label(i).containsIgnoreCase(search.getText())||String(collections[i%24]).containsIgnoreCase(search.getText())))rows.push_back(i);}
  list.updateContent();list.repaint();}
 int getNumRows()override{return (int)rows.size();}
 void paintListBoxItem(int r,Graphics&g,int w,int h,bool)override{if(r>=(int)rows.size())return;const int i=rows[(size_t)r];
  g.fillAll(i==p.selected?Colour(0xff0a63d8):Colour(0xee05060c));g.setColour(Colours::white);g.setFont(17.f);
  g.drawText(label(i),10,0,w-10,h,Justification::centredLeft);}
 void listBoxItemClicked(int r,const MouseEvent&)override{p.selected=rows[(size_t)r];list.repaint();}
 void listBoxItemDoubleClicked(int r,const MouseEvent&)override{const int i=rows[(size_t)r];p.fav[i]=!p.fav[i];list.repaint();}
 void move(int d){p.selected=(p.selected+d+300)%300;for(int r=0;r<(int)rows.size();++r)if(rows[(size_t)r]==p.selected)list.scrollToEnsureRowIsOnscreen(r);list.repaint();}
 Editor(Proc&x):AudioProcessorEditor(x),p(x){
  setLookAndFeel(&look);addAndMakeVisible(root);root.setBounds(0,0,1672,941);root.addAndMakeVisible(back);back.setBounds(root.getLocalBounds());
  root.addAndMakeVisible(list);list.setBounds(1032,176,440,282);list.setRowHeight(28);
  button("<",{1032,132,38,34},[this]{move(-1);});button(">",{1426,132,38,34},[this]{move(1);});
  root.addAndMakeVisible(filter);filter.setBounds(1080,132,190,34);filter.addItem("Todos",1);filter.addItem("Favoritos",2);
  for(int i=0;i<6;++i)filter.addItem(ps::catName[i],10+i);
  for(int i=0;i<24;++i)filter.addItem(String("Inspirada: ")+collections[i],20+i);
  filter.setSelectedId(1,dontSendNotification);filter.onChange=[this]{refilter();};
  root.addAndMakeVisible(search);search.setBounds(1276,132,144,34);search.setTextToShowWhenEmpty("Buscar",Colours::grey);search.onTextChange=[this]{refilter();};
  slider("bpm",{1025,521,98,30},Slider::LinearBar);
  button("TAP",{1126,521,34,30},[this]{const double t=Time::getMillisecondCounterHiRes(),d=t-lastTap;lastTap=t;
   if(d>250&&d<1000){auto*b=p.apvts.getParameter("bpm");b->setValueNotifyingHost(b->convertTo0to1(float(60000/d)));}});
  button(">",{1171,506,50,44},[this]{p.cmd=1;});button("II",{1236,506,50,44},[this]{p.cmd=2;});button("STOP",{1299,506,50,44},[this]{p.cmd=3;});
  combo("mode",{1361,521,116,28});
  combo("var",{236,524,120,28});combo("trans",{360,524,130,28});combo("single",{494,524,130,28});combo("piano",{628,524,160,28});
  slider("swing",{792,524,90,28},Slider::LinearBar);slider("intensity",{886,524,70,28},Slider::LinearBar);toggle("sync","SYNC",{960,524,46,28});
  const auto knob=Slider::RotaryHorizontalVerticalDrag;
  slider("master",{55,607,100,100},knob);slider("pan",{1533,620,84,84},knob);
  for(int i=0;i<10;++i)slider("eq"+String(i),{276+i*33+i/2,622,28,100},Slider::LinearVertical);
  const char* ids[4]={"thr","ratio","att","rel"};for(int i=0;i<4;++i)slider(ids[i],{661+i*78,630,56,56},knob);
  slider("revMix",{1020,645,58,58},knob);slider("decay",{1141,645,58,58},knob);slider("dlyMix",{1272,645,58,58},knob);slider("fb",{1393,645,58,58},knob);
  combo("revType",{1048,610,165,27});combo("dlyType",{1301,610,165,27});
  toggle("revOn","ON",{1000,588,32,24});toggle("dlyOn","ON",{1252,588,32,24});toggle("panOn","ON",{1503,588,32,24});
  root.addAndMakeVisible(kb);kb.setBounds(195,772,1457,158);kb.setAvailableRange(36,96);kb.setKeyWidth(1457.f/36);
  refilter();setSize(1254,706);root.setTransform(AffineTransform::scale(.75f));startTimerHz(25);
 }
 ~Editor()override{setLookAndFeel(nullptr);}
 void draw(Graphics&g){
  g.drawImageAt(art,0,0);
  for(int c=0;c<2;++c){const float n=jlimit(0.f,1.f,(Decibels::gainToDecibels(p.level[c].load())+48)/48);
   g.setColour(Colours::black.withAlpha(.82f));g.fillRect(c?1577:1519,197,44,int(291*(1-n)));}
  static const char* N[12]={"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"};const int code=p.chordCode;
  String text="Toca un acorde";
  if(code>=0){const int bass=code/1000,root=code%1000%12,q=code%1000/12;
   text=String(N[root])+ps::Q[q].name+(bass!=root?String("/")+N[bass]:String())+"   "+String(p.lib[(size_t)p.selected.load()].id);}
  if(p.samples.all.empty())text="SIN SAMPLES (ver README)";
  g.setColour(Colours::black.withAlpha(.85f));g.fillRect(16,522,214,32);g.setColour(Colours::gold);g.setFont(17.f);g.drawText(text,16,522,214,32,Justification::centred);
 }
 void timerCallback()override{back.repaint();list.repaint();}
};
