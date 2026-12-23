#include "PluginProcessor.h"
#include "PluginEditor.h"
using namespace juce;
static float hash01(unsigned s){s^=s<<13;s^=s>>17;s^=s<<5;return (s&0xffffff)/16777216.f;}
AudioProcessorValueTreeState::ParameterLayout GodParticleProcessor::layout(){
 std::vector<std::unique_ptr<RangedAudioParameter>> p;
 auto add=[&](const char*id,const char*n,float lo,float hi,float d){p.push_back(std::make_unique<AudioParameterFloat>(ParameterID{id,1},n,NormalisableRange<float>(lo,hi),d));};
 add("cutoff","Filter Cutoff",0,1,.72f);add("res","Resonance",0,1,.3f);add("amp","Amp",0,1,.8f);
 add("attack","Attack",0,1,.2f);add("release","Release",0,1,.5f);add("vibrato","Vibrato",0,1,.3f);
 add("drive","Drive",0,1,.1f);add("chorus","Chorus",0,1,.35f);add("delay","Delay",0,1,.25f);
 add("reverb","Reverb",0,1,.45f);add("master","Master",0,1,.8f);add("sampleBlend","Sample Blend",0,1,.9f);
 add("micBlend","Mic Blend",0,1,.35f);add("oneShotVol","One-Shot Vol",0,1,.5f);add("synthVol","Synth Vol",0,1,.85f);
 add("arpRate","Arp Rate",0,1,.4f);add("quality","Quality",0,3,0);
 p.push_back(std::make_unique<AudioParameterBool>(ParameterID{"arpOn",1},"Arp On",false));
 p.push_back(std::make_unique<AudioParameterBool>(ParameterID{"msCore",1},"Multisample Core",true));
 return {p.begin(),p.end()};
}
GodParticleProcessor::GodParticleProcessor():AudioProcessor(BusesProperties().withOutput("Output",AudioChannelSet::stereo(),true)),apvts(*this,nullptr,"PARAMS",layout()){}
void GodParticleProcessor::loadPreset(int i){currentPreset=jlimit(0,godparticle::kNumPresets-1,i);transformCount=0;transformSeed=0;archOverride=-1;xCut=xEnv=xFx=1;}
static void setP(GodParticleProcessor&pr,const char*id,float v){if(auto*p=pr.apvts.getParameter(id))p->setValueNotifyingHost(juce::jlimit(0.f,1.f,v));}
// Transform: endless same-preset/same-key core rebuild, warm caps, no screech/tap
void GodParticleProcessor::transform(){transformCount++;Random r((int64)(preset().seed^ (transformCount*2654435761u)));transformSeed=(unsigned)r.nextInt();
 archOverride=r.nextInt(godparticle::kNumArch);xCut=.55f+r.nextFloat()*.75f;xEnv=.5f+r.nextFloat();xFx=.4f+r.nextFloat();
 setP(*this,"cutoff",.25f+r.nextFloat()*.55f);setP(*this,"res",r.nextFloat()*.35f);setP(*this,"attack",r.nextFloat()*.6f);
 setP(*this,"release",.2f+r.nextFloat()*.7f);setP(*this,"vibrato",r.nextFloat()*.6f);setP(*this,"drive",r.nextFloat()*.25f);
 setP(*this,"chorus",r.nextFloat()*.8f);setP(*this,"delay",r.nextFloat()*.7f);setP(*this,"reverb",.15f+r.nextFloat()*.75f);}
void GodParticleProcessor::mutate(float amt){Random r;auto j=[&](const char*id){setP(*this,id,param(id)+(r.nextFloat()*2-1)*amt);};
 for(auto id:{"cutoff","res","attack","release","vibrato","drive","chorus","delay","reverb"})j(id);}
bool GodParticleProcessor::loadOneShot(const File&f){
 AudioFormatManager fm;fm.registerBasicFormats();std::unique_ptr<AudioFormatReader>r(fm.createReaderFor(f));
 if(!r)return false;oneShot.setSize((int)r->numChannels,(int)jmin<juce::int64>(r->lengthInSamples,(juce::int64)sampleRate*30));
 r->read(&oneShot,0,oneShot.getNumSamples(),0,true,true);oneShotRate=r->sampleRate;oneShotName=f.getFileName();return true;
}
void GodParticleProcessor::prepareToPlay(double sr,int){
 sampleRate=sr;keyboardState.reset();
 chorusBuf.assign((size_t)(sr*.05),0);delayL.assign((size_t)(sr*1.2),0);delayR.assign((size_t)(sr*1.2),0);
 preDelay.assign((size_t)(sr*.03),0);
 const int cl[]={1116,1188,1277,1356,1422,1491,1557,1617},al[]={556,441,341,225};
 for(int i=0;i<8;i++){combs[i].b.assign((size_t)(cl[i]*sr/44100),0);combs[i].p=0;combs[i].lp=0;}
 for(int i=0;i<4;i++){aps[i].b.assign((size_t)(al[i]*sr/44100),0);aps[i].p=0;}
}
static float osc(int wave,float ph){
 ph-=std::floor(ph);
 if(wave==0)return std::sin(ph*6.2831853f);
 if(wave==1)return 2.f*std::abs(2.f*ph-1.f)-1.f; // triangle (warm)
 if(wave==2){float s=2*ph-1;return s*.55f+ (2.f*std::abs(2.f*ph-1.f)-1.f)*.45f;} // softened saw
 return std::tanh(2.2f*std::sin(ph*6.2831853f))*.7f; // soft square
}
float GodParticleProcessor::renderVoice(GPVoice&v,float cutoffMul){
 const auto&a=arch();const auto&pr=preset();
 unsigned sd=pr.seed^transformSeed;float r1=hash01(sd),r2=hash01(sd^0x9e37),r3=hash01(sd^0x51f7);
 // per-preset musical variation, warm-capped
 float detune=jmin(12.f,a.detune*(0.7f+r1*.6f));
 float cutoff=jmin(4200.f,a.cutoff*(0.75f+r2*.5f)*xCut)*cutoffMul;
 float atk=jmax(.012f,a.atk*xEnv*(0.6f+param("attack")*.9f));
 float rel=jmax(.08f,a.rel*(0.5f+param("release")));
 v.age+=1.f/(float)sampleRate;
 float targetEnv=v.releasing?0.f:(v.age<atk? v.age/atk : a.sus+(1-a.sus)*std::exp(-(v.age-atk)/jmax(.05f,a.dec)));
 float coeff=v.releasing?1-std::exp(-1/(sampleRate*rel*.35)):jmin(1.f,1.f/(sampleRate*.004f));
 v.env+=(targetEnv-v.env)*coeff;
 if(v.releasing&&v.env<.0005f){v.active=false;return 0;}
 v.freq+=(v.target-v.freq)*v.glide;
 float vib=1.f+ (a.vib*.6f+param("vibrato")*.4f+modWheel*.5f)*.004f*std::sin(v.vibPh)*jmin(1.f,v.age*1.5f);
 v.vibPh+=6.2831853f*5.4f/(float)sampleRate;
 double f=v.freq*std::pow(2.0,a.oct)*vib*std::pow(2.0,pitchBend*2.0/12.0);
 float out=0;int unison=jlimit(1,5,(int)(2+r3*3));
 // multisample-style partial layer: velocity + round-robin variation, no noise/tap
 float rr=.92f+hash01(v.rr+(unsigned)v.note)*.16f;
 float bright=.55f+.45f*v.vel;
 const float partials[5]={1.f,2.f,3.f,4.f,5.f};
 float msGain=param("msCore")>0.5f?param("sampleBlend"):.25f;
 for(int u=0;u<unison;u++){
  float cents=(u-(unison-1)/2.f)*detune/jmax(1,unison-1);
  double fu=f*std::pow(2.0,cents/1200.0);
  v.phase[u]+=(float)(fu/sampleRate);
  out+=osc(a.wave,v.phase[u])*.55f;
  out+=osc(1,v.phase[u]*.5f)*a.layer2*.5f; // sub/octave layer
  for(int pi=1;pi<5;pi++){float g=msGain*bright*rr/(pi*pi*2.2f);out+=std::sin(v.phase[u]*partials[pi]*6.2831853f)*g;}
  if(a.fm>0)out+=std::sin(v.phase[u]*6.2831853f+std::sin(v.phase[u]*a.fmr*6.2831853f)*jmin(.55f,a.fm)*1.4f*std::exp(-v.age*2.f))*.22f;
 }
 out/=unison;
 out+=std::sin(v.phase[0]*3.14159265f)*a.sub*.5f;
 // formant-ish band emphasis (choir/woodwind), gentle
 if(a.formant>0){v.form+= (out-v.form)*jmin(1.f,900.f/(float)sampleRate);out+=v.form*a.formant*.35f;}
 // warm lowpass, resonance capped
 float fc=jlimit(80.f,4200.f,cutoff*(0.35f+param("cutoff")*1.1f)*(1.f+a.fenv*std::exp(-v.age*3.f)));
 float k=jmin(1.f,6.2831853f*fc/(float)sampleRate);
 float res=jmin(1.6f,a.res*(0.5f+param("res")));
 v.lp+=k*(out-v.lp+res*.18f*(out-v.lp2));v.lp2+=k*(v.lp-v.lp2);
 float drive=jmin(.14f,a.drive+param("drive")*.08f);
 float y=std::tanh(v.lp2*(1.f+drive*3.f));
 return y*v.env*v.vel*param("amp")*param("synthVol")*.5f;
}
void GodParticleProcessor::processBlock(AudioBuffer<float>&buf,MidiBuffer&midi){
 ScopedNoDenormals nd;keyboardState.processNextMidiBuffer(midi,0,buf.getNumSamples(),true);
 for(auto m:midi){auto msg=m.getMessage();
  if(msg.isNoteOn()){int n=msg.getNoteNumber();heldNotes[n]=1;
   int cap=param("quality")<1?6:(param("quality")<2?10:16);int active=0;for(auto&v:voices)if(v.active)active++;
   GPVoice*slot=nullptr;for(auto&v:voices)if(!v.active){slot=&v;break;}
   if(!slot||active>=cap){float oldest=-1;for(auto&v:voices)if(v.age>oldest){oldest=v.age;slot=&v;}}
   slot->start(n,msg.getFloatVelocity(),sampleRate,60.f,preset().seed+(unsigned)n*7919);
  }else if(msg.isNoteOff()){heldNotes[msg.getNoteNumber()]=0;if(!sustain)for(auto&v:voices)if(v.active&&v.note==msg.getNoteNumber())v.stop();}
  else if(msg.isPitchWheel())pitchBend=(msg.getPitchWheelValue()-8192)/8192.f;
  else if(msg.isController()){if(msg.getControllerNumber()==1)modWheel=msg.getControllerValue()/127.f;
   if(msg.getControllerNumber()==64){sustain=msg.getControllerValue()>=64;if(!sustain)for(auto&v:voices)if(v.active&&!heldNotes[v.note])v.stop();}}
 }
 buf.clear();auto*L=buf.getWritePointer(0);auto*R=buf.getNumChannels()>1?buf.getWritePointer(1):L;
 float chorusAmt=param("chorus")*arch().chorus*1.6f*xFx,delayAmt=param("delay")*arch().delay*1.8f*xFx,revAmt=param("reverb")*arch().reverb*1.7f*xFx;
 int delaySamples=(int)(sampleRate*.375f);
 for(int i=0;i<buf.getNumSamples();i++){
  // arp / auto-play (Auto OFF by default; editor toggles autoPlay)
  if(param("arpOn")>.5f||autoPlay){
   int interval=(int)(sampleRate*(0.5f-param("arpRate")*.38f));
   if(++arpCounter>=interval){arpCounter=0;arpStep++;
    int base=-1;for(int n=0;n<128;n++)if(heldNotes[n]){base=n;break;}
    if(base<0&&autoPlay)base=60;
    if(base>=0){const int pat[8]={0,3,7,10,12,10,7,3};int nn=base+pat[arpStep%8];
     if(arpNote>=0)for(auto&v:voices)if(v.active&&v.note==arpNote)v.stop();
     for(auto&v:voices)if(!v.active){v.start(nn,.65f,sampleRate,30.f,preset().seed+arpStep);break;}
     arpNote=nn;}
   }
  }
  float s=0;for(auto&v:voices)if(v.active)s+=renderVoice(v,1.f);
  // one-shot layer (fades, no click)
  if(oneShot.getNumSamples()>0){static double pos=0;bool any=false;for(auto&v:voices)if(v.active&&!v.releasing)any=true;
   if(any){int idx=(int)pos%oneShot.getNumSamples();float fade=jmin(1.f,idx/(float)(sampleRate*.012f));
    s+=oneShot.getSample(0,idx)*fade*param("oneShotVol")*.6f;pos+=oneShotRate/sampleRate;}else pos=0;}
  s=std::tanh(s*1.15f);
  // chorus
  chorusBuf[chorusPos]=s;float ch=0;
  if(chorusAmt>.01f){chorusPhase+=6.2831853f*.6f/(float)sampleRate;int off=(int)(sampleRate*.018f*(1+.5f*std::sin(chorusPhase)));
   ch=chorusBuf[(chorusPos-off+(int)chorusBuf.size())%(int)chorusBuf.size()]*chorusAmt*.35f;}
  chorusPos=(chorusPos+1)%(int)chorusBuf.size();
  // ping-pong-ish delay
  float dl=delayL[delayPos],dr=delayR[delayPos];
  delayL[delayPos]=s+dr*.32f;delayR[delayPos]=s+dl*.32f;delayPos=(delayPos+1)%jmax(1,delaySamples);
  // reverb
  float wet=0;preDelay[prePos]=s;float pre=preDelay[(prePos+1)%(int)preDelay.size()];prePos=(prePos+1)%(int)preDelay.size();
  for(auto&c:combs){float y=c.b[c.p];c.lp+=.28f*(y-c.lp);c.b[c.p]=pre+c.lp*.78f;c.p=(c.p+1)%(int)c.b.size();wet+=y;}
  wet*=.16f;for(auto&a:aps){float y=a.b[a.p];a.b[a.p]=wet+y*.5f;a.p=(a.p+1)%(int)a.b.size();wet=y*.5f+wet*.5f;}
  float outL=s+ch+dl*delayAmt*.5f+wet*revAmt;
  float outR=s-ch+dr*delayAmt*.5f+wet*revAmt*.92f;
  L[i]=jlimit(-.95f,.95f,outL*param("master"));if(R!=L)R[i]=jlimit(-.95f,.95f,outR*param("master"));
 }
}
void GodParticleProcessor::getStateInformation(MemoryBlock&d){auto st=apvts.copyState();st.setProperty("preset",currentPreset,nullptr);st.setProperty("auto",autoPlay,nullptr);st.setProperty("alive",alive,nullptr);st.setProperty("uiScale",uiScale,nullptr);MemoryOutputStream o(d,false);st.writeToStream(o);}
void GodParticleProcessor::setStateInformation(const void*data,int sz){auto st=ValueTree::readFromStream(MemoryInputStream(data,(size_t)sz,false));if(st.isValid()){apvts.replaceState(st);loadPreset((int)st.getProperty("preset",0));autoPlay=(bool)st.getProperty("auto",false);alive=(bool)st.getProperty("alive",false);uiScale=(float)st.getProperty("uiScale",.40f);}}
AudioProcessorEditor*GodParticleProcessor::createEditor(){return new GodParticleEditor(*this);}
AudioProcessor*JUCE_CALLTYPE createPluginFilter(){return new GodParticleProcessor();}
