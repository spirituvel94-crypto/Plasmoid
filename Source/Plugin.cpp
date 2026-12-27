#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
using namespace juce;

class Proc : public AudioProcessor {
public:
  AudioProcessorValueTreeState state;
  pl::Engine eng; std::atomic<bool> hold{false}; std::atomic<float> level{0};
  bool wasHold=false, held[128]={}; int program=0;
  static AudioProcessorValueTreeState::ParameterLayout layout(){
    AudioProcessorValueTreeState::ParameterLayout l;
    for(int i=0;i<pl::NP;++i){ float d=i<19?(pl::P[0].v[i]-'0')/9.f:.75f;
      l.add(std::make_unique<AudioParameterFloat>(ParameterID{"p"+String(i),1},pl::NAMES[i],NormalisableRange<float>(0.f,1.f),d)); }
    return l; }
  Proc():AudioProcessor(BusesProperties().withOutput("Out",AudioChannelSet::stereo(),true)),state(*this,nullptr,"S",layout()){}
  void load(int n){ program=jlimit(0,pl::NPRE-1,n);
    for(int i=0;i<19;++i) state.getParameter("p"+String(i))->setValueNotifyingHost((pl::P[program].v[i]-'0')/9.f); }
  void prepareToPlay(double s,int) override { eng.prepare(s); for(auto& h:held) h=false; wasHold=false; }
  void releaseResources() override {}
  bool isBusesLayoutSupported(const BusesLayout& l) const override { return l.getMainOutputChannelSet()==AudioChannelSet::stereo(); }
  int top() const { for(int i=127;i>=0;--i) if(held[i]) return i; return -1; }
  void processBlock(AudioBuffer<float>& buf,MidiBuffer& midi) override {
    ScopedNoDenormals nd; buf.clear();
    for(int i=0;i<pl::NP;++i) eng.p[i]=state.getRawParameterValue("p"+String(i))->load();
    float bpm=185;
    if(auto* h=getPlayHead()) if(auto pos=h->getPosition()){
      if(auto b=pos->getBpm()) bpm=jmax(40.f,(float)*b);
      if(pos->getIsPlaying()) if(auto q=pos->getPpqPosition()) if(*q>=0) eng.beats=*q; }
    const bool hd=hold.load();
    if(hd!=wasHold){ wasHold=hd; if(hd) eng.noteOn(48,1.f); else if(top()<0) eng.noteOff(); }
    float* L=buf.getWritePointer(0); float* R=buf.getWritePointer(1); int done=0;
    for(const auto meta:midi){ const int at=jlimit(done,buf.getNumSamples(),meta.samplePosition);
      eng.render(L+done,R+done,at-done,bpm); done=at; const auto m=meta.getMessage();
      if(m.isNoteOn()){ held[m.getNoteNumber()]=true; eng.noteOn(m.getNoteNumber(),m.getFloatVelocity()); }
      else if(m.isNoteOff()){ held[m.getNoteNumber()]=false; const int t=top(); if(t>=0) eng.noteOn(t,.8f); else if(!wasHold) eng.noteOff(); }
      else if(m.isAllNotesOff()||m.isAllSoundOff()){ for(auto& h:held) h=false; eng.noteOff(); } }
    eng.render(L+done,R+done,buf.getNumSamples()-done,bpm);
    level=eng.level;
  }
  AudioProcessorEditor* createEditor() override;
  bool hasEditor() const override { return true; }
  const String getName() const override { return "Plasmoid"; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  double getTailLengthSeconds() const override { return 6; }
  int getNumPrograms() override { return pl::NPRE; }
  int getCurrentProgram() override { return program; }
  void setCurrentProgram(int i) override { if(i!=program) load(i); }
  const String getProgramName(int i) override { return pl::P[jlimit(0,pl::NPRE-1,i)].name; }
  void changeProgramName(int,const String&) override {}
  void getStateInformation(MemoryBlock& d) override { auto s=state.copyState(); s.setProperty("program",program,nullptr); if(auto x=s.createXml()) copyXmlToBinary(*x,d); }
  void setStateInformation(const void* d,int s) override { if(auto x=getXmlFromBinary(d,s)){ auto t=ValueTree::fromXml(*x); program=t.getProperty("program",0); state.replaceState(t); } }
};

static Path blob(Point<float> c,float r,float t,float amt,int lobes){
  Path p; for(int i=0;i<=48;++i){ const float a=i*MathConstants<float>::twoPi/48;
    const float rr=r*(1+amt*std::sin(a*lobes+t)+amt*.6f*std::sin(a*2-t*1.7f));
    const auto q=c.getPointOnCircumference(rr,a); if(i==0) p.startNewSubPath(q); else p.lineTo(q); }
  p.closeSubPath(); return p; }

struct Look : LookAndFeel_V4 {
  float t=0;
  void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float v,float a0,float a1,Slider& s) override {
    const Point<float> c(x+w*.5f,y+h*.5f); const float r=jmin(w,h)*.38f, a=a0+(a1-a0)*v;
    const auto col=Colour::fromHSV(std::fmod(.3f+v*.6f,1.f),.85f,1.f,1.f);
    auto body=blob(c,r,t*2+(float)(s.getName().hashCode()%7),.03f+v*.08f,3+(int)(v*5));
    g.setGradientFill(ColourGradient(col.withAlpha(.85f),c.x,c.y,Colour(0xff12002b),c.x+r,c.y+r,true));
    g.fillPath(body); g.setColour(col); g.strokePath(body,PathStrokeType(1.5f));
    const auto d=c.getPointOnCircumference(r*.72f,a);
    g.setColour(Colours::white); g.fillEllipse(d.x-4,d.y-4,8,8);
    Path arc; arc.addCentredArc(c.x,c.y,r+7,r+7,0,a0,a,true); g.setColour(col.withAlpha(.8f)); g.strokePath(arc,PathStrokeType(2.f)); }
};

class Ed : public AudioProcessorEditor, private Timer {
  Proc& pr; Look look; Slider k[pl::NP]; Label lab[pl::NP];
  std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> at[pl::NP];
  ComboBox box; TextButton prev{"<"},next{">"},holdB{"HOLD"}; float lv=0;
public:
  Ed(Proc& p):AudioProcessorEditor(p),pr(p){
    setLookAndFeel(&look);
    for(int i=0;i<pl::NP;++i){ k[i].setName(pl::NAMES[i]); k[i].setSliderStyle(Slider::RotaryHorizontalVerticalDrag); k[i].setTextBoxStyle(Slider::NoTextBox,false,0,0);
      k[i].setPopupDisplayEnabled(true,false,this); addAndMakeVisible(k[i]);
      at[i]=std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(pr.state,"p"+String(i),k[i]);
      lab[i].setText(pl::NAMES[i],dontSendNotification); lab[i].setJustificationType(Justification::centred); addAndMakeVisible(lab[i]); }
    for(int i=0;i<pl::NPRE;++i) box.addItem(pl::P[i].name,i+1);
    box.setSelectedId(pr.program+1,dontSendNotification);
    box.onChange=[this]{ pr.load(box.getSelectedId()-1); };
    prev.onClick=[this]{ pr.load((pr.program+pl::NPRE-1)%pl::NPRE); };
    next.onClick=[this]{ pr.load((pr.program+1)%pl::NPRE); };
    holdB.setClickingTogglesState(true); holdB.setToggleState(pr.hold,dontSendNotification);
    holdB.setColour(TextButton::buttonOnColourId,Colour(0xff39ff88)); holdB.setColour(TextButton::textColourOnId,Colours::black);
    holdB.onClick=[this]{ pr.hold=holdB.getToggleState(); };
    for(Component* c:{(Component*)&box,(Component*)&prev,(Component*)&next,(Component*)&holdB}) addAndMakeVisible(c);
    setSize(900,720); startTimerHz(30); }
  ~Ed() override { setLookAndFeel(nullptr); }
  void timerCallback() override { look.t+=.04f+lv*.12f; lv=pr.level;
    if(box.getSelectedId()!=pr.program+1) box.setSelectedId(pr.program+1,dontSendNotification); repaint(); }
  void paint(Graphics& g) override {
    g.fillAll(Colour(0xff07000f)); const float t=look.t;
    const Point<float> c(450,165);
    for(int i=14;i>0;--i){ g.setColour(Colour::fromHSV(std::fmod(i*.07f+t*.05f,1.f),.9f,1.f,.10f+lv*.15f));
      g.strokePath(blob(c,i*34.f+std::fmod(t*30,34.f),t+i*.5f,.09f+lv*.1f,5),PathStrokeType(3.f)); }
    g.setGradientFill(ColourGradient(Colour(0xff39ff88),c.x,c.y,Colour(0xffff2ec4),c.x+90,c.y+60,true));
    g.fillPath(blob(c,58+lv*50,t*3,.1f+lv*.25f,6));
    for(int i=0;i<10;++i){ const float a=t*(.3f+i*.04f)+i*2.1f; const auto q=c.getPointOnCircumference(110+40*std::sin(t+i),a);
      g.setColour(Colour(0xff00e5ff).withAlpha(.7f)); g.fillPath(blob(q,6+lv*14+(i%3)*3,t*4+i,.2f,3)); }
    g.setColour(Colours::white); g.setFont(FontOptions(38.f,Font::bold)); g.drawText("PLASMOID",24,16,260,40,Justification::left);
    static const char* G[5]={"BLOOP","TIMBRE","LIQUID FILTER","SEQUENCE","FX"};
    for(int col=0;col<5;++col){ const Rectangle<float> r(8+col*178.f,300,172,412);
      g.setColour(Colour(0xff14002a).withAlpha(.85f)); g.fillRoundedRectangle(r,60);
      g.setColour(Colour::fromHSV(.3f+col*.14f,.8f,1.f,1.f)); g.drawRoundedRectangle(r,60,1.5f);
      g.setFont(FontOptions(15.f,Font::bold)); g.drawText(G[col],r.withHeight(34).toNearestInt(),Justification::centred); }
  }
  void resized() override {
    prev.setBounds(590,24,36,28); box.setBounds(630,24,210,28); next.setBounds(844,24,36,28); holdB.setBounds(405,252,90,32);
    // column, knob indices
    static const int map[5][4]={{0,1,5,-1},{2,3,4,18},{6,7,8,-1},{11,12,13,14},{16,17,19,-1}};
    static const int extra[3][2]={{15,0},{9,2},{10,2}};
    int count[5]={};
    auto put=[&](int i,int col){ const int row=count[col]++; const int x=8+col*178+(row%2?52:30), y=334+row*(col==2?74:92);
      const int sz=col==2?56:72; k[i].setBounds(x+(72-sz)/2,y,sz,sz); lab[i].setBounds(x-14,y+sz-4,100,18); };
    for(int col=0;col<5;++col) for(int j=0;j<4;++j) if(map[col][j]>=0) put(map[col][j],col);
    for(auto& e:extra) put(e[0],e[1]); }
};
AudioProcessorEditor* Proc::createEditor(){ return new Ed(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){ return new Proc(); }
