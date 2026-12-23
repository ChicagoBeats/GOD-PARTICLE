#pragma once
#include "PluginProcessor.h"
#include <vector>
#include <memory>
// GOD PARTICLE — all interfaces: MAIN (exact artwork), EDIT sound design,
// FX, ARP/clip, 1-SHOT, OPTIONS, INFO. Every control attached to APVTS.
class GodParticleEditor : public juce::AudioProcessorEditor, public juce::Timer,
    public juce::ListBoxModel, public juce::FileDragAndDropTarget {
public:
    explicit GodParticleEditor(GodParticleProcessor&);
    ~GodParticleEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;
    int getNumRows() override;
    void paintListBoxItem(int, juce::Graphics&, int, int, bool) override;
    void listBoxItemClicked(int, const juce::MouseEvent&) override;
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray&, int, int) override;
private:
    struct Item { std::unique_ptr<juce::Component> comp; std::unique_ptr<juce::Label> label; int page; };
    struct Section { juce::String name; int page; std::vector<juce::String> ids;
                     std::unique_ptr<juce::TextButton> dice; std::unique_ptr<juce::ToggleButton> lock; };
    GodParticleProcessor& proc;
    juce::MidiKeyboardComponent keyboard;
    juce::ListBox presetList;
    juce::ComboBox expBox;
    juce::TextEditor search;
    juce::Label title, presetLabel, infoLabel, pageTitle;
    juce::Image artwork, soundDesignArt, oneShotArt;
    int view = 0, pageStart = 0;
    float sparkle = 0;
    std::vector<int> filtered;
    std::vector<Item> items;
    std::vector<Section> sections;
    std::vector<std::shared_ptr<void>> owned; // APVTS attachments
    std::vector<std::unique_ptr<juce::TextButton>> buttons;
    juce::TextButton *prevBtn{}, *nextBtn{}, *nextPageBtn{}, *autoBtn{}, *aliveBtn{}, *playBtn{},
                     *catDice{}, *transformBtn{}, *mutateBtn{}, *mutatePlusBtn{}, *randAllBtn{};
    std::vector<juce::TextButton*> tabs;
    juce::Slider uiScaleSlider;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TextButton& addButton(const juce::String& text, int page, std::function<void()> fn);
    void addSlider(int page, const juce::String& id, const juce::String& label);
    void addChoice(int page, const juce::String& id, const juce::String& label);
    void addToggle(int page, const juce::String& id, const juce::String& label);
    void addSection(const juce::String& name, int page, std::vector<juce::String> ids);
    void randomizeSection(Section& s);
    void rebuildFilter();
    void showPreset(int);
    void setView(int);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GodParticleEditor)
};
