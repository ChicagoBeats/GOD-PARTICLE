#pragma once
#include "PluginProcessor.h"
// GOD PARTICLE main interface: star-cluster theme, wide preset browser
// (visualizer dimmed behind text), Filter/Amp modifiers, Master strip,
// EDIT/FX/ARP/1-SHOT/OPTIONS, Auto OFF next to Alive OFF, 40% default.
class GodParticleEditor:public juce::AudioProcessorEditor,public juce::Timer,public juce::ListBoxModel,public juce::FileDragAndDropTarget{
public:
 explicit GodParticleEditor(GodParticleProcessor&); ~GodParticleEditor() override;
 void paint(juce::Graphics&) override; void resized() override; void timerCallback() override;
 int getNumRows() override; void paintListBoxItem(int,juce::Graphics&,int,int,bool) override;
 void listBoxItemClicked(int,const juce::MouseEvent&) override;
 bool isInterestedInFileDrag(const juce::StringArray&) override; void filesDropped(const juce::StringArray&,int,int) override;
private:
 GodParticleProcessor&proc;
 juce::MidiKeyboardComponent keyboard;
 juce::ListBox presetList,catList; juce::ComboBox expBox; juce::TextEditor search;
 juce::TextButton prevBtn{"<"},nextBtn{">"},nextPageBtn{"Next >"},autoBtn{"Auto OFF"},aliveBtn{"Alive OFF"},playBtn{"Play"};
 juce::TextButton catDice{"Cat Dice"},transformBtn{"Transform"},mutateBtn{"Mutate"},mutatePlusBtn{"Mutate+"},randAllBtn{"Randomize Everything"};
 juce::TextButton sectionDice[12]; juce::Image artwork;
 juce::TextButton tabMain{"MAIN"},tabEdit{"EDIT"},tabFx{"FX"},tabArp{"ARP"},tabShot{"1-SHOT"},tabOpt{"OPTIONS"};
 juce::Slider cutoff,res,amp,attack,release,vibrato,drive,chorus,delay,reverb,master,uiScaleSlider;
 juce::Label title,presetLabel,infoLabel; int view=0,pageStart=0; float sparkle=0;
 std::vector<int> filtered; juce::StringArray cats;
 std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att[12];
 void rebuildFilter(); void randomizeSection(int); void showPreset(int); void setView(int);
 JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GodParticleEditor)
};
