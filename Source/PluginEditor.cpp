#include "PluginEditor.h"
#include "BinaryData.h"
using namespace juce;using namespace godparticle;
static Colour bg{0xff050914},panel{0xcc0a1226},line{0xff2b6cff},gold{0xffffc857},txt{0xffeaf2ff},dim{0xff8fb3e8};
GodParticleEditor::GodParticleEditor(GodParticleProcessor&p):AudioProcessorEditor(p),proc(p),keyboard(p.keyboardState,MidiKeyboardComponent::horizontalKeyboard){
 setResizable(true,true);setResizeLimits(640,480,2560,1920);
 float s=jlimit(.25f,2.f,proc.uiScale);setSize((int)(1536*s),(int)(1152*s)); // 40% default
 title.setText("GOD PARTICLE  by Hazel Bandz",dontSendNotification);title.setFont(Font(22,Font::bold));title.setColour(Label::textColourId,gold);
 presetLabel.setColour(Label::textColourId,txt);infoLabel.setColour(Label::textColourId,dim);infoLabel.setJustificationType(Justification::topLeft);
 for(auto*b:{&prevBtn,&nextBtn,&nextPageBtn,&autoBtn,&aliveBtn,&playBtn,&catDice,&transformBtn,&mutateBtn,&mutatePlusBtn,&randAllBtn,&tabMain,&tabEdit,&tabFx,&tabArp,&tabShot,&tabOpt}){
  b->setColour(TextButton::buttonColourId,Colour(0xff10224d));b->setColour(TextButton::textColourOffId,txt);addAndMakeVisible(b);}
 addAndMakeVisible(title);addAndMakeVisible(presetLabel);addAndMakeVisible(infoLabel);
 addAndMakeVisible(keyboard);addAndMakeVisible(presetList);addAndMakeVisible(catList);addAndMakeVisible(expBox);addAndMakeVisible(search);
 presetList.setModel(this);presetList.setColour(ListBox::backgroundColourId,Colour(0xaa071026));
 search.setTextToShowWhenEmpty("Search 9,836 sounds...",dim);
 expBox.addItem("All Expansions",1);for(int i=0;i<kNumExpansions;i++)expBox.addItem(kExpansions[i],i+2);expBox.setSelectedId(1);
 Slider*sliders[12]={&cutoff,&res,&amp,&attack,&release,&vibrato,&drive,&chorus,&delay,&reverb,&master,&uiScaleSlider};
 const char*ids[11]={"cutoff","res","amp","attack","release","vibrato","drive","chorus","delay","reverb","master"};
 for(int i=0;i<12;i++){sliders[i]->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);sliders[i]->setTextBoxStyle(Slider::NoTextBox,false,0,0);
  sliders[i]->setColour(Slider::rotarySliderFillColourId,line);addAndMakeVisible(sliders[i]);
  if(i<11)att[i]=std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc.apvts,ids[i],*sliders[i]);}
 uiScaleSlider.setRange(.25,2);uiScaleSlider.setValue(proc.uiScale);
 uiScaleSlider.onValueChange=[this]{proc.uiScale=(float)uiScaleSlider.getValue();setSize((int)(1536*proc.uiScale),(int)(1152*proc.uiScale));};
 prevBtn.onClick=[this]{showPreset(proc.currentPreset-1);};
 nextBtn.onClick=[this]{showPreset(proc.currentPreset+1);};
 // Simple menu: max 400 shown, Next loads fresh list from top, next preset highlighted
 nextPageBtn.onClick=[this]{pageStart+=400;if(pageStart>=(int)filtered.size())pageStart=0;presetList.updateContent();presetList.repaint();
  if(pageStart<(int)filtered.size()){presetList.selectRow(0);showPreset(filtered[pageStart]);}};
 autoBtn.onClick=[this]{proc.autoPlay=!proc.autoPlay;autoBtn.setButtonText(proc.autoPlay?"Auto ON":"Auto OFF");};
 aliveBtn.onClick=[this]{proc.alive=!proc.alive;aliveBtn.setButtonText(proc.alive?"Alive ON":"Alive OFF");if(proc.alive)startTimerHz(24);else stopTimer();repaint();};
 playBtn.onClick=[this]{proc.keyboardState.noteOn(1,60,.8f);Timer::callAfterDelay(900,[this]{proc.keyboardState.noteOff(1,60,0);});};
 expBox.onChange=[this]{rebuildFilter();};search.onTextChange=[this]{rebuildFilter();};
 tabMain.onClick=[this]{setView(0);};tabEdit.onClick=[this]{setView(1);};tabFx.onClick=[this]{setView(2);};
 tabArp.onClick=[this]{setView(3);};tabShot.onClick=[this]{setView(4);};tabOpt.onClick=[this]{setView(5);};
 artwork=ImageCache::getFromMemory(BinaryData::artwork_jpg,BinaryData::artwork_jpgSize);
 const char*sec[12]={"OSC Dice","Sub Dice","Filter Dice","Env Dice","LFO Dice","Mod Dice","Quad Dice","Char Dice","Globals Dice","Mixer Dice","FX Dice","Arp Dice"};
 for(int i=0;i<12;i++){sectionDice[i].setButtonText(sec[i]);sectionDice[i].setColour(TextButton::buttonColourId,Colour(0xcc10224d));sectionDice[i].setColour(TextButton::textColourOffId,txt);addAndMakeVisible(sectionDice[i]);sectionDice[i].onClick=[this,i]{randomizeSection(i);};}
 randAllBtn.onClick=[this]{for(int i=0;i<12;i++)randomizeSection(i);proc.transform();showPreset(proc.currentPreset);};
 // Category dice: random preset ONLY within current preset category
 catDice.onClick=[this]{int cat=proc.preset().cat;std::vector<int>pool;for(int i=0;i<kNumPresets;i++)if(kPresets[i].cat==cat)pool.push_back(i);
  if(!pool.empty())showPreset(pool[Random::getSystemRandom().nextInt((int)pool.size())]);};
 transformBtn.onClick=[this]{proc.transform();auto&pr=proc.preset();presetLabel.setText(String(pr.name)+" Transform "+String(proc.transformCount)+" (same key) | "+kCategories[pr.cat],dontSendNotification);};
 mutateBtn.onClick=[this]{proc.mutate(.18f);};mutatePlusBtn.onClick=[this]{proc.mutate(.55f);};
 keyboard.setAvailableRange(36,84);rebuildFilter();showPreset(proc.currentPreset);
}
GodParticleEditor::~GodParticleEditor(){stopTimer();}
void GodParticleEditor::setView(int v){view=v;repaint();resized();}
void GodParticleEditor::rebuildFilter(){
 filtered.clear();auto q=search.getText().toLowerCase();int exp=expBox.getSelectedId()-2;
 for(int i=0;i<kNumPresets;i++){auto&pr=kPresets[i];if(exp>=0&&pr.exp!=exp)continue;
  if(q.isNotEmpty()&&!String(pr.name).toLowerCase().contains(q)&&!String(kCategories[pr.cat]).toLowerCase().contains(q))continue;
  filtered.push_back(i);}
 pageStart=0;presetList.updateContent();presetList.repaint();
 infoLabel.setText(String(kNumPresets)+" sounds - "+String(kNumExpansions)+" expansions - "+String(kNumCategories)+" categories\nMultisample core ON - Auto OFF - Alive OFF - 40% default - very low CPU",dontSendNotification);
}
void GodParticleEditor::showPreset(int i){proc.loadPreset(i);auto&pr=proc.preset();
 presetLabel.setText(String(kArch[pr.arch].code)+"  "+pr.name+"   |   "+kExpansions[pr.exp]+" / "+kCategories[pr.cat],dontSendNotification);}
int GodParticleEditor::getNumRows(){return jmin(400,(int)filtered.size()-pageStart);}
void GodParticleEditor::paintListBoxItem(int row,Graphics&g,int w,int h,bool sel){
 int idx=pageStart+row;if(idx<0||idx>=(int)filtered.size())return;auto&pr=kPresets[filtered[idx]];
 if(sel)g.fillAll(Colour(0xff173a7a));g.setColour(sel?gold:txt);g.setFont(14);
 g.drawText(String(kArch[pr.arch].code)+"  "+pr.name,8,0,w-16,h,Justification::centredLeft);
 g.setColour(dim);g.drawText(kCategories[pr.cat],w/2,0,w/2-8,h,Justification::centredRight);
}
void GodParticleEditor::listBoxItemClicked(int row,const MouseEvent&){int idx=pageStart+row;if(idx<(int)filtered.size())showPreset(filtered[idx]);}
bool GodParticleEditor::isInterestedInFileDrag(const StringArray&f){return f.size()>0;}
void GodParticleEditor::filesDropped(const StringArray&f,int,int){if(f.size()&&proc.loadOneShot(File(f[0])))infoLabel.setText("One-shot loaded: "+proc.oneShotName+" (OSC A/B blend, own volume in OPTIONS)",dontSendNotification);}
void GodParticleEditor::randomizeSection(int sec){Random r;auto setP=[&](const char*id,float v){if(auto*p=proc.apvts.getParameter(id))p->setValueNotifyingHost(jlimit(0.f,1.f,v));};
 switch(sec%12){
  case 0: proc.transform(); break; // OSC core
  case 1: setP("sampleBlend",.4f+r.nextFloat()*.6f);setP("micBlend",r.nextFloat()*.7f);break;
  case 2: setP("cutoff",.25f+r.nextFloat()*.55f);setP("res",r.nextFloat()*.35f);break;
  case 3: setP("attack",r.nextFloat()*.6f);setP("release",.2f+r.nextFloat()*.7f);break;
  case 4: setP("vibrato",r.nextFloat()*.7f);break;
  case 5: setP("vibrato",r.nextFloat());setP("chorus",r.nextFloat()*.8f);break;
  case 6: setP("synthVol",.6f+r.nextFloat()*.4f);setP("oneShotVol",r.nextFloat()*.8f);break;
  case 7: setP("drive",r.nextFloat()*.25f);break;
  case 8: setP("amp",.6f+r.nextFloat()*.4f);setP("master",.6f+r.nextFloat()*.4f);break;
  case 9: setP("synthVol",.5f+r.nextFloat()*.5f);setP("sampleBlend",r.nextFloat());break;
  case 10:setP("chorus",r.nextFloat()*.8f);setP("delay",r.nextFloat()*.7f);setP("reverb",.15f+r.nextFloat()*.75f);break;
  default:setP("arpRate",r.nextFloat());break;}}
void GodParticleEditor::timerCallback(){sparkle+=.04f;repaint();}
void GodParticleEditor::paint(Graphics&g){
 g.fillAll(bg); if(artwork.isValid())g.drawImage(artwork,getLocalBounds().toFloat()); g.setColour(Colour(0x66050914)); g.fillRect(getLocalBounds());
 // dense star cluster theme, dimmed behind browser/visualizer text
 Random rnd(12345);for(int i=0;i<700;i++){float x=rnd.nextFloat()*getWidth(),y=rnd.nextFloat()*getHeight()*.72f;
  float tw=proc.alive?.6f+.4f*std::sin(sparkle*3+i):.55f;g.setColour(Colour::fromHSV(.58f+rnd.nextFloat()*.12f,.55f,tw,.5f));
  g.fillEllipse(x,y,rnd.nextFloat()*2.2f+.6f,rnd.nextFloat()*2.2f+.6f);}
 g.setColour(panel);g.fillRoundedRectangle(getLocalBounds().reduced(8).toFloat(),14.f);
 g.setColour(line);g.drawRoundedRectangle(getLocalBounds().reduced(8).toFloat(),14.f,1.5f);
 g.setColour(dim);g.setFont(13);
 const char*viewNames[]={"MAIN - wide preset browser","EDIT - sound design (OSC A/B/C, filters, envelopes, macros, randomizers + padlocks in DAW automation)","FX - chorus / delay / reverb / drive (drag-drop order in web version)","ARP - arpeggiator + clip sequencer","1-SHOT - drag WAV/OGG/MP3 here, OSC A-B blend, separate volumes","OPTIONS - quality Low default, UI 25-200% (40% default), MIDI, multisample core/blend"};
 g.drawText(viewNames[view],16,getHeight()-150,getWidth()-32,20,Justification::centredLeft);
}
void GodParticleEditor::resized(){
 auto r=getLocalBounds().reduced(16);auto top=r.removeFromTop(44);
 title.setBounds(top.removeFromLeft(jmin(430,getWidth()/2)));presetLabel.setBounds(top.removeFromLeft(jmax(200,getWidth()/3)));
 prevBtn.setBounds(top.removeFromLeft(36));nextBtn.setBounds(top.removeFromLeft(36));playBtn.setBounds(top.removeFromLeft(64));
 auto tabs=r.removeFromTop(34);for(auto*b:{&tabMain,&tabEdit,&tabFx,&tabArp,&tabShot,&tabOpt})b->setBounds(tabs.removeFromLeft(92));
 autoBtn.setBounds(tabs.removeFromLeft(92));aliveBtn.setBounds(tabs.removeFromLeft(92)); // Auto next to Alive
 auto diceRow=r.removeFromTop(30);catDice.setBounds(diceRow.removeFromLeft(90));randAllBtn.setBounds(diceRow.removeFromLeft(170));
 for(int i=0;i<12;i++)sectionDice[i].setBounds(diceRow.removeFromLeft(jmax(52,diceRow.getWidth()/jmax(1,12-i))));
 keyboard.setBounds(r.removeFromBottom(110));
 auto mutRow=r.removeFromBottom(64);auto mutCol=mutRow.removeFromRight(150);
 transformBtn.setBounds(mutCol.removeFromTop(30)); // Transform directly above Mutate
 mutateBtn.setBounds(mutCol.removeFromLeft(75));mutatePlusBtn.setBounds(mutCol);
 auto masterStrip=r.removeFromBottom(76);
 Slider*ms[4]={&cutoff,&delay,&reverb,&master};const char*ml[4]={"Master Filter","Delay","Reverb","Output"};
 for(int i=0;i<4;i++){auto c=masterStrip.removeFromLeft(110);ms[i]->setBounds(c);ms[i]->setName(ml[i]);}
 infoLabel.setBounds(masterStrip);
 auto left=r.removeFromLeft(150),right=r.removeFromRight(150);
 cutoff.setBounds(left.removeFromTop(110));res.setBounds(left.removeFromTop(110));drive.setBounds(left);
 amp.setBounds(right.removeFromTop(110));attack.setBounds(right.removeFromTop(110));release.setBounds(right);
 auto browserTop=r.removeFromTop(36);expBox.setBounds(browserTop.removeFromLeft(getWidth()/3));search.setBounds(browserTop.removeFromLeft(getWidth()/3));nextPageBtn.setBounds(browserTop.removeFromLeft(110));
 presetList.setBounds(r);
 chorus.setBounds(0,0,0,0);vibrato.setBounds(0,0,0,0);uiScaleSlider.setBounds(getWidth()-130,86,110,28);
}
