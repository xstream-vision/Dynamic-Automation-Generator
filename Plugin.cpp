// Copyright (c) 2026 Kefren Productions
// SPDX-License-Identifier: AGPL-3.0-only
#include <juce_audio_utils/juce_audio_utils.h>
#include "DSP.h"
#include "BinaryData.h"
#include <array>
#include <atomic>
#include "Pacing.h"
#include "DAGNativeBridge.h"
using namespace juce;
class Processor : public AudioProcessor, private HighResolutionTimer, private AsyncUpdater {
public:
 AudioProcessorValueTreeState state;
 Engine engine; CurveEnvelope curve; InputMeter inputMeter;
 std::atomic<float> level{-120},value{0},graph{0};
 std::atomic<double> actualSR{48000}; std::atomic<unsigned> blockSize{0};
 std::atomic<bool> hostPlaying{false}, nativeUnavailable{false};
 AbstractFifo fifo{8192}; std::array<TimedValue,8192> pending{};
 unsigned producerEpoch=0; std::atomic<unsigned> currentEpoch{0};
 int previousTransmission=-1,activeRate=0,lastMode=-1;
 bool previousEnabled=false,gesture=false; int64_t expectedSample=-1;
 double previousBlockTime=0,phase=0; float lastSent=-1;
 static NormalisableRange<float> timeRange(String id,float lo,float hi){
 if(id=="attack"||id=="release"||id=="hold") { const float shift=id=="hold"?1.f:0.f; return NormalisableRange<float>(lo,hi,[shift](float a,float b,float t){return (a+shift)*std::pow((b+shift)/(a+shift),t)-shift;},[shift](float a,float b,float v){return std::log((v+shift)/(a+shift))/std::log((b+shift)/(a+shift));}); } return NormalisableRange<float>(lo,hi); }
 static AudioProcessorValueTreeState::ParameterLayout layout(){AudioProcessorValueTreeState::ParameterLayout p; auto f=[&](const char* id,const char* name,float lo,float hi,float def){p.add(std::make_unique<AudioParameterFloat>(ParameterID{id,1},name,timeRange(id,lo,hi),def,AudioParameterFloatAttributes().withAutomatable(String(id)=="value")));};p.add(std::make_unique<AudioParameterChoice>(ParameterID{"mode",1},"Measurement Mode",StringArray{"Peak","RMS","LUFS Momentary","LUFS Short-Term"},1,AudioParameterChoiceAttributes().withAutomatable(false)));f("threshold","Threshold",-100,-5,-60);f("outgain","Output Gain",0,4,1);f("offset","Output Offset",-1,1,0);p.add(std::make_unique<AudioParameterChoice>(ParameterID{"rate",1},"Automation Rate",StringArray{"30 Hz","60 Hz","100 Hz","200 Hz"},1,AudioParameterChoiceAttributes().withAutomatable(false)));f("attack","Attack",.1,1000,10);f("hold","Hold",0,1000,0);f("release","Release",5,5000,150);p.add(std::make_unique<AudioParameterBool>(ParameterID{"enable",1},"Enable",true,AudioParameterBoolAttributes().withAutomatable(false)));p.add(std::make_unique<AudioParameterBool>(ParameterID{"invert",1},"Invert",false,AudioParameterBoolAttributes().withAutomatable(false)));f("value","Automation Value",0,1,0);p.add(std::make_unique<AudioParameterChoice>(ParameterID{"transmission",1},"Automation Transmission",StringArray{"Universal","High Precision"},0,AudioParameterChoiceAttributes().withAutomatable(false)));return p;}
 Processor():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)),state(*this,nullptr,"DAG",layout()){HighResolutionTimer::startTimer(1);} ~Processor() override{HighResolutionTimer::stopTimer();cancelPendingUpdate();if(gesture)state.getParameter("value")->endChangeGesture();}
 float get(const char* id){return state.getRawParameterValue(id)->load();}
 void hiResTimerCallback() override { triggerAsyncUpdate(); }
 void handleAsyncUpdate() override {
  auto* parameter=state.getParameter("value");
  const bool edit=get("enable")>.5f && hostPlaying.load() && get("transmission")<.5f;
  if(edit&&!gesture){parameter->beginChangeGesture();gesture=true;lastSent=-1;}
  if(!edit&&gesture){parameter->endChangeGesture();gesture=false;}
  const double now=Time::getMillisecondCounterHiRes();
  const double period=1000.0/std::array<int,4>{30,60,100,200}[std::clamp(int(get("rate")),0,3)];
  int a,b,c,d; fifo.prepareToRead(fifo.getNumReady(),a,b,c,d);
  int latest=-1,consumed=0;
  for(int i=0;i<b+d;++i){const auto& e=pending[i<b?a+i:c+i-b];
   if(e.epoch!=currentEpoch.load()||!edit){++consumed;continue;}
   if(e.due>now)break; latest=i;++consumed;
  }
  if(latest>=0){const auto& e=pending[latest<b?a+latest:c+latest-b];
   if(now-e.due<=std::max(50.0,2*period)&&std::abs(e.value-lastSent)>0.00001f){parameter->setValueNotifyingHost(e.value);lastSent=e.value;}
  }
  fifo.finishedRead(consumed);
 }
 void prepareToPlay(double sr,int) override {
  actualSR.store(sr);engine.prepare(sr);inputMeter.prepare(sr);setLatencySamples(0);
  lastMode=-1;curve.reset();activeRate=0;phase=0;previousBlockTime=0;
  expectedSample=-1;previousEnabled=false;hostPlaying.store(false);nativeUnavailable.store(false);currentEpoch.store(++producerEpoch);
 }
 void releaseResources() override {hostPlaying.store(false);}
 bool isBusesLayoutSupported(const BusesLayout& l)const override{return l.getMainInputChannelSet()==AudioChannelSet::stereo()&&l.getMainOutputChannelSet()==AudioChannelSet::stereo();}
 void processBlock(AudioBuffer<float>& b,MidiBuffer&) override {
  ScopedNoDenormals no;blockSize.store(unsigned(b.getNumSamples()));if(b.getNumChannels()<2)return;
  int m=std::clamp(int(get("mode")),0,3);
  if(m!=lastMode){inputMeter.prepare(engine.sr);lastMode=m;curve.reset();}
  const double a=get("attack"),h=get("hold"),r=get("release"),lo=get("threshold"),gain=get("outgain"),offset=get("offset");
  const bool inv=get("invert")>.5f;const int rate=std::array<int,4>{30,60,100,200}[std::clamp(int(get("rate")),0,3)];
  if(rate!=activeRate){activeRate=rate;phase=0;currentEpoch.store(++producerEpoch);}
  const int tx=get("transmission")>.5f?2:3;bool playing=false;int64_t sample=-1;
  if(auto* ph=getPlayHead())if(auto pos=ph->getPosition()){if(auto s=pos->getTimeInSamples())sample=*s;playing=pos->getIsPlaying();}
  hostPlaying.store(playing);const bool enabled=get("enable")>.5f&&playing;
  const double now=Time::getMillisecondCounterHiRes(),blockMs=1000.0*b.getNumSamples()/engine.sr;
  if((expectedSample>=0&&sample>=0&&sample!=expectedSample)||tx!=previousTransmission||enabled!=previousEnabled||(previousBlockTime>0&&now-previousBlockTime>std::max(100.0,4*blockMs))){currentEpoch.store(++producerEpoch);nativeUnavailable.store(false);}
  expectedSample=playing&&sample>=0?sample+b.getNumSamples():-1;previousTransmission=tx;previousEnabled=enabled;previousBlockTime=now;
  auto* parameter=state.getParameter("value");
  for(int i=0;i<b.getNumSamples();++i){
   double l=b.getSample(0,i),rr=b.getSample(1,i);double db=engine.tick(l,rr,m);
   level.store(float(inputMeter.tick(l,rr,m,db)));double x=std::clamp((db-lo)/(-lo),0.,1.);
   if(m<2)x=curve.tick(l,rr,m,lo,a,h,r,engine.sr);
   double y=x*gain+offset;float v=float(std::clamp(inv?1-y:y,0.,1.));
   phase+=rate;if(phase<engine.sr)continue;phase-=engine.sr;value.store(v);graph.store(v);
   if(!enabled)continue;
   if(tx==2){parameter->setValue(v);if(!dag_native::emit(parameter->getParameterIndex(),i,v))nativeUnavailable.store(true);}
   else {int a1,n1,a2,n2;fifo.prepareToWrite(1,a1,n1,a2,n2);TimedValue event{v,now+1000.0*i/engine.sr,producerEpoch};if(n1)pending[a1]=event;else if(n2)pending[a2]=event;fifo.finishedWrite(n1+n2);}
  }
 }
 const String getName()const override{return "Dynamic Automation Generator";}bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}bool isMidiEffect()const override{return false;}double getTailLengthSeconds()const override{return 0;}int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}const String getProgramName(int)override{return {};}void changeProgramName(int,const String&)override{}bool hasEditor()const override{return true;}AudioProcessorEditor* createEditor()override;
 void getStateInformation(MemoryBlock& b)override{auto xml=state.copyState().createXml();xml->setAttribute("dagVersion",61);copyXmlToBinary(*xml,b);}void setStateInformation(const void* d,int n)override{if(auto xml=getXmlFromBinary(d,n))if(xml->hasTagName(state.state.getType())){auto tree=ValueTree::fromXml(*xml);if(xml->getIntAttribute("dagVersion",0)<54){for(auto child:tree)if(child.getProperty("id").toString()=="transmission")child.setProperty("value",child.getProperty("value").toString().getIntValue()==2?1:0,nullptr);}for(int i=tree.getNumChildren()-1;i>=0;--i){auto child=tree.getChild(i);auto id=child.getProperty("id").toString();if(id=="timing"||id=="compmode"||id=="compms"||id=="devicebuffer"||id=="response")tree.removeChild(i,nullptr);else if(id=="mode"&&static_cast<float>(child.getProperty("value"))>3.f)child.setProperty("value",1,nullptr);}state.replaceState(tree);}}
};
class TimeDisplaySlider : public Slider { public:
 int kind;
 explicit TimeDisplaySlider(int k):Slider(Slider::RotaryHorizontalVerticalDrag,Slider::TextBoxBelow),kind(k){}
 String getTextFromValue(double v) override {if(kind>=3)return (v<10.0?String(v,1):String(roundToInt(v)))+" ms";return String(v,kind==0?1:kind==1?2:3)+(kind==0?" dB":kind==1?" x":"");}
 double getValueFromText(const String& t) override {auto v=t.getDoubleValue();return kind>=3&&t.trimEnd().endsWith(" s")?v*1000:v;}
};
class RackLook:public LookAndFeel_V4 {public:
 bool silver=false;
 Image strip=ImageCache::getFromMemory(BinaryData::knobstrip_png,BinaryData::knobstrip_pngSize);
 Image knob=ImageCache::getFromMemory(BinaryData::knob_png,BinaryData::knob_pngSize);
 Slider::SliderLayout getSliderLayout(Slider& s) override { if(s.getName()=="mode" || s.getName()=="rate") return LookAndFeel_V4::getSliderLayout(s); Slider::SliderLayout l; l.sliderBounds=Rectangle<int>(0,0,s.getWidth(),s.getHeight()-22); l.textBoxBounds=Rectangle<int>((s.getWidth()-78)/2,s.getHeight()-22,78,22); return l; }
 void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float pos,float start,float end,Slider& slider) override {
 float r=std::min(w,h)*.35f,cx=x+w*.5f,cy=y+h*.5f; g.setColour(Colours::black.withAlpha(.55f));g.fillEllipse(cx-r+2,cy-r+4,2*r,2*r);g.setOpacity(slider.isEnabled()?1.f:.45f);
 {int f=juce::jlimit(0,127,int(std::round(pos*127)));int z=123;g.drawImage(strip,int(cx-r),int(cy-r),int(2*r),int(2*r),(f%16)*z,(f/16)*z,z,z);g.setOpacity(1);return;}

 }
 Font getTextButtonFont(TextButton& b,int h) override { if(b.getName()=="help") return Font(14.0f,Font::plain); return LookAndFeel_V4::getTextButtonFont(b,h); }
 void drawButtonBackground(Graphics& g,Button& b,const Colour&,bool,bool) override {
 auto n=b.getName();if(n=="enable"||n=="invert"){bool on=b.getToggleState();auto im=n=="enable"?(on?ImageCache::getFromMemory(BinaryData::enable_on_png,BinaryData::enable_on_pngSize):ImageCache::getFromMemory(BinaryData::enable_off_png,BinaryData::enable_off_pngSize)):(on?ImageCache::getFromMemory(BinaryData::invert_on_png,BinaryData::invert_on_pngSize):ImageCache::getFromMemory(BinaryData::invert_off_png,BinaryData::invert_off_pngSize));g.drawImage(im,b.getLocalBounds().toFloat());return;}
 if(n=="skin"||n=="transmission"){bool up=n=="transmission"?b.getToggleState():!b.getToggleState();auto im=up?ImageCache::getFromMemory(BinaryData::lever_up_png,BinaryData::lever_up_pngSize):ImageCache::getFromMemory(BinaryData::lever_down_png,BinaryData::lever_down_pngSize);g.drawImage(im,b.getLocalBounds().toFloat());return;}
 if(n=="help"){g.setColour(silver?Colour(b.isDown()?0xffa5a5a2:b.isMouseOver()?0xffc7c7c4:0xffd5d5d2):Colour(b.isDown()?0xff343b40:b.isMouseOver()?0xff292f33:0xff141719));g.fillRoundedRectangle(b.getLocalBounds().toFloat(),3);g.setColour(Colour(0xff9a9a91));g.drawRoundedRectangle(b.getLocalBounds().toFloat().reduced(1),3,1);return;}
 g.setColour(Colour(0xff141719));g.fillRoundedRectangle(b.getLocalBounds().toFloat(),4);g.setColour(Colour(0xff9a9a91));g.drawRoundedRectangle(b.getLocalBounds().toFloat().reduced(1),4,1);g.setColour(b.getToggleState()?Colour(0xffffb45e):Colour(0xff555555));g.fillEllipse(5,5,8,8);
 }
};
class HelpWindow final : public DocumentWindow {
public:
 HelpWindow(bool silver) : DocumentWindow("DAG - User Manual", Colour(0xff202426), DocumentWindow::closeButton) {
  auto* text = new TextEditor();
  text->setMultiLine(true, true); text->setReturnKeyStartsNewLine(true);
  text->setReadOnly(true); text->setScrollbarsShown(true); text->setCaretVisible(false);
  text->setFont(Font(19.0f));
  applyColours(*text, silver);
  text->setText(String::fromUTF8(BinaryData::README_txt, BinaryData::README_txtSize), false);
  text->setCaretPosition(0);
  setUsingNativeTitleBar(true); setContentOwned(text, false);
  setResizable(true, false); setResizeLimits(360, 260, 1600, 1200);
  centreWithSize(820, 680);
 }
 void setSkin(bool silver) { if(auto* text=dynamic_cast<TextEditor*>(getContentComponent())) { applyColours(*text,silver); } }
 static void applyColours(TextEditor& text,bool silver) {
  const auto fg=Colour(silver?0xff17191a:0xffe6d9bd);
  text.setColour(TextEditor::backgroundColourId,Colour(silver?0xffd5d5d2:0xff202426));
  text.setColour(TextEditor::textColourId,fg);
  text.setColour(TextEditor::outlineColourId,fg.withAlpha(0.35f));
  text.setColour(TextEditor::highlightColourId,Colour(silver?0xffaeb9c2:0xff46545c));
  text.setColour(TextEditor::highlightedTextColourId,fg);
  text.applyFontToAllText(Font(19.0f), true);
 }
 void closeButtonPressed() override { setVisible(false); }
};
class Editor:public AudioProcessorEditor,private Timer{Processor& p;RackLook look;Slider mode{Slider::RotaryHorizontalVerticalDrag,Slider::NoTextBox},rate{Slider::RotaryHorizontalVerticalDrag,Slider::NoTextBox};TextButton skin{"DARK / SILVER"},transmission{"UNIVERSAL / HIGH PRECISION"},enable{""},invert{""};Image dark=ImageCache::getFromMemory(BinaryData::dark_print_png,BinaryData::dark_print_pngSize),silver=ImageCache::getFromMemory(BinaryData::silver_print_png,BinaryData::silver_print_pngSize);std::vector<std::unique_ptr<Slider>> knobs;std::vector<std::unique_ptr<Label>> labels;std::vector<std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment>> att;std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> ma,ra;std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> ta;std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> ea,ia;std::array<float,240> white{},orange{};ApplicationProperties prefs;TextButton help{"Help"};std::unique_ptr<HelpWindow> helpWindow;
public:Editor(Processor& x):AudioProcessorEditor(x),p(x){PropertiesFile::Options opts;opts.applicationName="DAG";opts.filenameSuffix="settings";opts.folderName="Kefren Productions";opts.osxLibrarySubFolder="Application Support";prefs.setStorageParameters(opts);setLookAndFeel(&look);setSize(1200,400);mode.setName("mode");rate.setName("rate");for(auto* q:{&mode,&rate}){q->setRange(0,3,1);q->setRotaryParameters(MathConstants<float>::pi*1.25f,MathConstants<float>::pi*2.75f,true);addAndMakeVisible(*q);}mode.setBounds(62,245,112,100);rate.setBounds(180,245,112,100);ma=std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(p.state,"mode",mode);ra=std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(p.state,"rate",rate);transmission.setName("transmission");transmission.setClickingTogglesState(true);addAndMakeVisible(transmission);transmission.setBounds(302,276,150,32);ta=std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(p.state,"transmission",transmission);skin.setName("skin");skin.setClickingTogglesState(true);addAndMakeVisible(skin);skin.setBounds(1015,151,110,28);skin.setToggleState(prefs.getUserSettings()->getIntValue("skin",1)==2,dontSendNotification);skin.onClick=[this]{prefs.getUserSettings()->setValue("skin",skin.getToggleState()?2:1);prefs.saveIfNeeded();applySkin();};enable.setName("enable");invert.setName("invert");for(auto* b:{&enable,&invert}){b->setClickingTogglesState(true);addAndMakeVisible(*b);b->setColour(TextButton::buttonColourId,Colour(0xff303438));b->setColour(TextButton::buttonOnColourId,Colour(0xff9a6226));}enable.setBounds(1009,75,52,52);invert.setBounds(1074,75,52,52);ea=std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(p.state,"enable",enable);ia=std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(p.state,"invert",invert);const char* ids[]={"threshold","outgain","offset","attack","hold","release"};const char* names[]={"Threshold","Output Gain","Output Offset","Attack","Hold","Release"};for(int i=0;i<6;++i){int xx=470+((i+3)%6)*108,yy=225;auto s=std::make_unique<TimeDisplaySlider>(i);s->setName(ids[i]);s->setRotaryParameters(MathConstants<float>::pi*1.25f,MathConstants<float>::pi*2.75f,true);s->setTextBoxStyle(Slider::TextBoxBelow,false,78,22);s->setBounds(xx,yy+22,100,108);s->setNumDecimalPlacesToDisplay(i==1||i==2?2:1);s->setColour(Slider::textBoxTextColourId,Colour(0xffffd18a));s->setColour(Slider::textBoxBackgroundColourId,Colour(0xff14191b));addAndMakeVisible(*s);auto l=std::make_unique<Label>(String(),String(names[i]).toUpperCase());l->setFont(Font(13.f,Font::bold));l->setJustificationType(Justification::centred);l->setBounds(xx-4,yy,108,22);addAndMakeVisible(*l);att.push_back(std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(p.state,ids[i],*s));s->textFromValueFunction=[i](double v){if(i>=3)return (v<10.0?String(v,1):String(roundToInt(v)))+" ms";return String(v,i==0?1:i==1?2:3)+(i==0?" dB":i==1?" x":"");};s->valueFromTextFunction=[i](const String& t){return t.getDoubleValue()*(i>=3&&t.trimEnd().endsWith(" s")?1000:1);};s->updateText();knobs.push_back(std::move(s));labels.push_back(std::move(l));}
 
 
 
 
 

 help.setName("help");
 help.setColour(TextButton::textColourOffId,Colour(0xffe6d9bd));
 addAndMakeVisible(help);help.setBounds(73,156,64,21);
 help.onClick=[this]{if(!helpWindow)helpWindow=std::make_unique<HelpWindow>(look.silver);helpWindow->setVisible(true);helpWindow->toFront(true);};
 white.fill(-120.f);applySkin();startTimerHz(30);}
 ~Editor() override{stopTimer();helpWindow.reset();setLookAndFeel(nullptr);}void applySkin(){look.silver=skin.getToggleState();help.setColour(TextButton::textColourOffId,Colour(look.silver?0xff17191a:0xffe6d9bd));if(helpWindow)helpWindow->setSkin(look.silver);transmission.setButtonText("");transmission.setBounds(345,260,64,64);skin.setButtonText("");skin.setBounds(1039,134,56,56);for(auto& l:labels)l->setVisible(false);repaint();}
 void timerCallback()override{for(int i=3;i<6;++i)knobs[i]->setEnabled(p.get("mode")<2);std::move(white.begin()+1,white.end(),white.begin());std::move(orange.begin()+1,orange.end(),orange.begin());white.back()=p.level.load();orange.back()=p.graph.load();repaint();}
 void paint(Graphics& g)override{
 auto fg=look.silver?Colour(0xff17191a):Colour(0xffe6d9bd);g.fillAll(Colour(0xff090d0e));
 g.setColour(Colour(0xff111416));g.fillRoundedRectangle(300,22,680,174,8);g.setColour(Colour(0xff777777));g.drawRoundedRectangle(300,22,680,174,8,2);g.setColour(Colour(0xff090d0e));g.fillRoundedRectangle(328,42,624,134,3);g.fillRect(320,33,640,152);
 g.setFont(12.f);g.setColour(Colour(0xffc4d2cc));g.drawText("INPUT  "+String(p.level.load(),1)+" dB / LUFS",334,39,250,20,Justification::centredLeft);g.setColour(Colour(0xffffb45e));g.drawText("AUTO  "+String(p.value.load(),3),690,39,210,20,Justification::centredRight);
 const float threshold=std::clamp(p.get("threshold"),-100.f,-5.f); auto norm=[threshold](float db){return std::clamp((db-threshold)/(-threshold),0.f,1.f);};for(int i=0;i<=4;++i){g.setColour(Colour(0xff34413e));g.drawHorizontalLine(60+i*28,365,905);g.setColour(Colour(0xffaab7b2));g.setFont(10.f);g.drawFittedText(String(roundToInt(threshold*i/4.f)),329,54+i*28,31,12,Justification::centredRight,1,0.8f);}for(int i=0;i<=10;++i){g.setColour(Colour(0xff26302f));g.drawVerticalLine(365+i*54,60,172);}
 Path w,o;w.startNewSubPath(365,172);for(int i=0;i<240;++i){float xx=365+i*540.f/239;w.lineTo(xx,172-112*norm(white[i]));if(i==0)o.startNewSubPath(xx,172-112*orange[i]);else o.lineTo(xx,172-112*orange[i]);}w.lineTo(905,172);w.closeSubPath();g.setColour(Colours::lightgrey.withAlpha(.38f));g.fillPath(w);g.setColour(Colour(0xffffa34e));g.strokePath(o,PathStrokeType(1.7f));for(int i=0;i<20;++i){g.setColour(i<std::clamp((white.back()+60.f)/60.f,0.f,1.f)*20?(i>17?Colours::red:i>13?Colours::orange:Colour(0xff6bdd38)):Colour(0xff28332b));g.fillRect(925,169-i*6,20,4);}
 {ColourGradient glass(Colours::white.withAlpha(.045f),350.f,60.f,Colours::transparentWhite,720.f,172.f,false);g.setGradientFill(glass);g.fillRect(365,60,540,112);}
 {g.drawImage(look.silver?silver:dark,getLocalBounds().toFloat());{for(int j=0;j<2;++j){bool active=int(p.get("transmission"))==j;float y=j==1?242.f:334.f;g.setColour(Colour(0xff090909));g.fillEllipse(308.f,y-2,14.f,14.f);ColourGradient lens(active?Colour(0xffffe2a0):Colour(0xff5b584a),312.f,y+2,active?Colour(0xffa64a08):Colour(0xff171713),320.f,y+12,true);g.setGradientFill(lens);g.fillEllipse(310.f,y,10.f,10.f);g.setColour(Colours::white.withAlpha(active?.65f:.2f));g.fillEllipse(312.f,y+1,3.f,2.f);}} g.setColour(fg);g.setFont(11.f);}
 g.setColour(fg);g.setFont(11.f);double blockMs=1000.0*p.blockSize.load()/p.actualSR.load();g.drawText("Process buffer: "+String(blockMs,2)+" ms",65,375,220,18,Justification::centredLeft);if(p.get("transmission")>.5f&&p.nativeUnavailable.load())g.drawText("Host rejected native automation. Try Universal.",300,375,830,18,Justification::centredLeft);else if(blockMs>3)g.drawText("For precise automation, prefer a process buffer of 3 ms or less.",300,375,830,18,Justification::centredLeft);else g.drawText("Red zones: fast envelope settings may introduce sampling artifacts.",300,375,830,18,Justification::centredLeft);
 }

};
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);} AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}
