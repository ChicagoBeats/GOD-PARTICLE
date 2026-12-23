#include "PluginEditor.h"
#include "BinaryData.h"
using namespace juce;
using namespace godparticle;
static Colour bg{0xff050914}, panel{0xd90a1226}, line{0xff2b6cff}, gold{0xffffc857},
              txt{0xffeaf2ff}, dim{0xff8fb3e8}, btnCol{0xe610224d};
static const char* pageNames[] = {"MAIN","EDIT","FX","ARP","1-SHOT","OPTIONS","INFO"};

TextButton& GodParticleEditor::addButton(const String& text, int page, std::function<void()> fn) {
    auto b = std::make_unique<TextButton>(text);
    b->setColour(TextButton::buttonColourId, btnCol);
    b->setColour(TextButton::textColourOffId, txt);
    b->onClick = std::move(fn);
    addAndMakeVisible(*b);
    buttons.push_back(std::move(b));
    (void)page;
    return *buttons.back();
}
void GodParticleEditor::addSlider(int page, const String& id, const String& label) {
    auto s = std::make_unique<Slider>();
    s->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    s->setTextBoxStyle(Slider::TextBoxBelow, false, 64, 14);
    s->setColour(Slider::rotarySliderFillColourId, line);
    s->setColour(Slider::textBoxTextColourId, txt);
    owned.push_back(std::make_shared<AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, id, *s));
    auto l = std::make_unique<Label>(String(), label);
    l->setColour(Label::textColourId, txt); l->setJustificationType(Justification::centred);
    l->setFont(Font(11.f, Font::bold));
    addAndMakeVisible(*s); addAndMakeVisible(*l);
    items.push_back({std::move(s), std::move(l), page});
}
void GodParticleEditor::addChoice(int page, const String& id, const String& label) {
    auto c = std::make_unique<ComboBox>();
    if (auto* p = dynamic_cast<AudioParameterChoice*>(proc.apvts.getParameter(id)))
        c->addItemList(p->choices, 1);
    owned.push_back(std::make_shared<AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, id, *c));
    auto l = std::make_unique<Label>(String(), label);
    l->setColour(Label::textColourId, txt); l->setJustificationType(Justification::centred);
    l->setFont(Font(11.f, Font::bold));
    addAndMakeVisible(*c); addAndMakeVisible(*l);
    items.push_back({std::move(c), std::move(l), page});
}
void GodParticleEditor::addToggle(int page, const String& id, const String& label) {
    auto t = std::make_unique<ToggleButton>(label);
    t->setColour(ToggleButton::textColourId, txt);
    owned.push_back(std::make_shared<AudioProcessorValueTreeState::ButtonAttachment>(proc.apvts, id, *t));
    auto l = std::make_unique<Label>();
    addAndMakeVisible(*t);
    items.push_back({std::move(t), std::move(l), page});
}
void GodParticleEditor::addSection(const String& name, int page, std::vector<String> ids) {
    Section s; s.name = name; s.page = page; s.ids = std::move(ids);
    s.dice = std::make_unique<TextButton>(name + " Dice");
    s.dice->setColour(TextButton::buttonColourId, btnCol);
    s.dice->setColour(TextButton::textColourOffId, gold);
    s.lock = std::make_unique<ToggleButton>("Lock");
    s.lock->setColour(ToggleButton::textColourId, dim);
    addAndMakeVisible(*s.dice); addAndMakeVisible(*s.lock);
    sections.push_back(std::move(s));
    size_t idx = sections.size() - 1;
    sections[idx].dice->onClick = [this, idx] { randomizeSection(sections[idx]); };
}
void GodParticleEditor::randomizeSection(Section& s) {
    if (s.lock->getToggleState()) return;
    Random r;
    for (auto& id : s.ids)
        if (auto* p = proc.apvts.getParameter(id))
            p->setValueNotifyingHost(jlimit(0.05f, 0.85f, r.nextFloat())); // warm-safe range
}

GodParticleEditor::GodParticleEditor(GodParticleProcessor& p)
    : AudioProcessorEditor(p), proc(p),
      keyboard(p.keyboardState, MidiKeyboardComponent::horizontalKeyboard) {
    setResizable(true, true); setResizeLimits(640, 480, 2560, 1920);
    float sc = jlimit(.25f, 2.f, proc.uiScale);
    setSize((int)(1536 * sc), (int)(1152 * sc)); // 40% default
    artwork = ImageCache::getFromMemory(BinaryData::artwork_jpg, BinaryData::artwork_jpgSize);
    soundDesignArt = ImageCache::getFromMemory(BinaryData::soundDesign_jpg, BinaryData::soundDesign_jpgSize);
    oneShotArt = ImageCache::getFromMemory(BinaryData::oneShot_jpg, BinaryData::oneShot_jpgSize);
    title.setText("GOD PARTICLE  by Hazel Bandz", dontSendNotification);
    title.setFont(Font(20.f, Font::bold)); title.setColour(Label::textColourId, gold);
    presetLabel.setColour(Label::textColourId, txt);
    infoLabel.setColour(Label::textColourId, dim);
    infoLabel.setJustificationType(Justification::topLeft);
    pageTitle.setFont(Font(18.f, Font::bold)); pageTitle.setColour(Label::textColourId, gold);
    addAndMakeVisible(title); addAndMakeVisible(presetLabel);
    addAndMakeVisible(infoLabel); addAndMakeVisible(pageTitle);
    addAndMakeVisible(keyboard); addAndMakeVisible(presetList);
    addAndMakeVisible(expBox); addAndMakeVisible(search);
    presetList.setModel(this);
    presetList.setColour(ListBox::backgroundColourId, Colour(0xb3071026));
    search.setTextToShowWhenEmpty("Search 9,836 sounds...", dim);
    expBox.addItem("All Expansions", 1);
    for (int i = 0; i < kNumExpansions; i++) expBox.addItem(kExpansions[i], i + 2);
    expBox.setSelectedId(1, dontSendNotification);
    expBox.onChange = [this] { rebuildFilter(); };
    search.onTextChange = [this] { rebuildFilter(); };

    for (int i = 0; i < 7; i++)
        tabs.push_back(&addButton(pageNames[i], i, [this, i] { setView(i); }));
    prevBtn = &addButton("<", 0, [this] { showPreset(proc.currentPreset - 1); });
    nextBtn = &addButton(">", 0, [this] { showPreset(proc.currentPreset + 1); });
    playBtn = &addButton("Play", 0, [this] {
        proc.keyboardState.noteOn(1, 60, .8f);
        Timer::callAfterDelay(900, [this] { proc.keyboardState.noteOff(1, 60, 0); });
    });
    autoBtn = &addButton(proc.autoPlay ? "Auto ON" : "Auto OFF", 0, [this] {
        proc.autoPlay = !proc.autoPlay;
        autoBtn->setButtonText(proc.autoPlay ? "Auto ON" : "Auto OFF");
    });
    aliveBtn = &addButton(proc.alive ? "Alive ON" : "Alive OFF", 0, [this] {
        proc.alive = !proc.alive;
        aliveBtn->setButtonText(proc.alive ? "Alive ON" : "Alive OFF");
        if (proc.alive) startTimerHz(24); else stopTimer();
        repaint();
    });
    nextPageBtn = &addButton("Next >", 0, [this] {
        pageStart += 400;
        if (pageStart >= (int)filtered.size()) pageStart = 0;
        presetList.updateContent(); presetList.repaint();
        if (pageStart < (int)filtered.size()) { presetList.selectRow(0); showPreset(filtered[(size_t)pageStart]); }
    });
    catDice = &addButton("Cat Dice", 0, [this] {
        int cat = proc.preset().cat; std::vector<int> pool;
        for (int i = 0; i < kNumPresets; i++) if (kPresets[i].cat == cat) pool.push_back(i);
        if (!pool.empty()) showPreset(pool[(size_t)Random::getSystemRandom().nextInt((int)pool.size())]);
    });
    transformBtn = &addButton("Transform", 0, [this] {
        proc.transform();
        presetLabel.setText(String(proc.preset().name) + " Transform " + String(proc.transformCount)
                            + " (same key) | " + kCategories[proc.preset().cat], dontSendNotification);
    });
    mutateBtn = &addButton("Mutate", 0, [this] { proc.mutate(.18f); });
    mutatePlusBtn = &addButton("Mutate+", 0, [this] { proc.mutate(.55f); });
    randAllBtn = &addButton("Randomize Everything", 1, [this] {
        for (auto& s : sections) randomizeSection(s);
        proc.transform(); showPreset(proc.currentPreset);
    });
    addButton("Load One-Shot File...", 4, [this] {
        chooser = std::make_unique<FileChooser>("Load one-shot (WAV/OGG/MP3/AIFF)",
                                                File(), "*.wav;*.ogg;*.mp3;*.aif;*.aiff;*.flac");
        chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
            [this](const FileChooser& fc) {
                auto f = fc.getResult();
                if (f.existsAsFile() && proc.loadOneShot(f))
                    infoLabel.setText("One-shot loaded: " + proc.oneShotName, dontSendNotification);
            });
    });
    addButton("Save State Hint: DAW project saves preset + all settings", 5, [] {});

    // MAIN knobs (Filter/Amp modifiers + Master strip)
    addSlider(0, "cutoff", "Filter Cutoff"); addSlider(0, "res", "Resonance");
    addSlider(0, "drive", "Drive");         addSlider(0, "amp", "Amp");
    addSlider(0, "attack", "Attack");       addSlider(0, "release", "Release");
    addSlider(0, "cutoff", "Master Filter");addSlider(0, "delay", "Delay");
    addSlider(0, "reverb", "Reverb");       addSlider(0, "master", "Output");

    // EDIT — sound design
    for (auto pre : {"oscA", "oscB", "oscC"}) {
        String P = pre, L = P.toUpperCase();
        addChoice(1, P + "Wave", L + " Wave");
        addSlider(1, P + "Level", L + " Level");
        addSlider(1, P + "Detune", L + " Detune");
        addSlider(1, P + "Oct", L + " Octave");
    }
    addSlider(1, "subLevel", "Sub");        addSlider(1, "fmAmt", "FM");
    addSlider(1, "layerBlend", "Layer Blend"); addSlider(1, "sampleBlend", "Sample Blend");
    addSlider(1, "micBlend", "Mic Blend");
    addChoice(1, "filterType", "Filter Type");
    addSlider(1, "cutoff", "Cutoff");       addSlider(1, "res", "Resonance");
    addSlider(1, "filterEnv", "Filter Env");
    addSlider(1, "attack", "Attack");       addSlider(1, "decay", "Decay");
    addSlider(1, "sustain", "Sustain");     addSlider(1, "release", "Release");
    addChoice(1, "lfoShape", "LFO Shape");
    addSlider(1, "lfoRate", "LFO Rate");    addSlider(1, "lfoDepth", "LFO Depth");
    addSlider(1, "vibrato", "Vibrato");     addSlider(1, "modCut", "Mod>Cutoff");
    addSlider(1, "modPitch", "Mod>Pitch");
    addSlider(1, "quad1", "Quad 1"); addSlider(1, "quad2", "Quad 2");
    addSlider(1, "quad3", "Quad 3"); addSlider(1, "quad4", "Quad 4");
    addSlider(1, "glide", "Glide");         addSlider(1, "character", "Character");
    addSlider(1, "macro1", "Macro 1"); addSlider(1, "macro2", "Macro 2");
    addSlider(1, "macro3", "Macro 3"); addSlider(1, "macro4", "Macro 4");
    addSlider(1, "synthVol", "Synth Vol");  addSlider(1, "amp", "Amp");

    // FX
    addSlider(2, "chorus", "Chorus");       addSlider(2, "chorusRate", "Chorus Rate");
    addSlider(2, "chorusDepth", "Chorus Depth");
    addSlider(2, "delay", "Delay");         addSlider(2, "delayTime", "Delay Time");
    addSlider(2, "delayFb", "Delay Feedback");
    addSlider(2, "reverb", "Reverb");       addSlider(2, "reverbSize", "Reverb Size");
    addSlider(2, "reverbDamp", "Reverb Damp");
    addSlider(2, "drive", "Drive");         addSlider(2, "eqLow", "EQ Low");
    addSlider(2, "eqHigh", "EQ High");      addSlider(2, "master", "Output");

    // ARP / clip sequencer
    addToggle(3, "arpOn", "Arpeggiator On");
    addToggle(3, "clipOn", "Clip Sequencer On");
    addChoice(3, "arpMode", "Arp Mode");
    addChoice(3, "seqPattern", "Clip Pattern");
    addSlider(3, "arpRate", "Rate");        addSlider(3, "arpGate", "Gate");
    addSlider(3, "arpOct", "Octaves");      addSlider(3, "glide", "Glide");

    // 1-SHOT
    addSlider(4, "oneShotVol", "One-Shot Vol");
    addSlider(4, "synthVol", "Synth Vol");
    addSlider(4, "layerBlend", "OSC Blend");
    addSlider(4, "oneShotPitch", "One-Shot Pitch");
    addToggle(4, "oneShotLoop", "Loop One-Shot");

    // OPTIONS
    addSlider(5, "quality", "Quality (0 Low-3 Ultra)");
    addToggle(5, "msCore", "Multisample Core");
    addSlider(5, "sampleBlend", "Sample Blend");
    addSlider(5, "micBlend", "Mic Blend");
    addSlider(5, "velCurve", "Velocity Curve");
    addSlider(5, "masterTune", "Master Tune");
    addSlider(5, "master", "Output");
    uiScaleSlider.setRange(.25, 2.0);
    uiScaleSlider.setValue(proc.uiScale, dontSendNotification);
    uiScaleSlider.setSliderStyle(Slider::LinearHorizontal);
    uiScaleSlider.onValueChange = [this] {
        proc.uiScale = (float)uiScaleSlider.getValue();
        setSize((int)(1536 * proc.uiScale), (int)(1152 * proc.uiScale));
    };
    addAndMakeVisible(uiScaleSlider);

    // Section randomizers + padlocks (every section, every page)
    addSection("OSC", 1, {"oscALevel","oscADetune","oscBLevel","oscBDetune","oscCLevel","oscCDetune","subLevel","fmAmt"});
    addSection("Filter", 1, {"cutoff","res","filterEnv"});
    addSection("Env", 1, {"attack","decay","sustain","release"});
    addSection("LFO/Mod", 1, {"lfoRate","lfoDepth","vibrato","modCut","modPitch"});
    addSection("Quad", 1, {"quad1","quad2","quad3","quad4"});
    addSection("Character", 1, {"glide","character","macro1","macro2","macro3","macro4"});
    addSection("Mixer", 1, {"synthVol","amp","sampleBlend","micBlend","layerBlend"});
    addSection("FX", 2, {"chorus","chorusRate","chorusDepth","delay","delayTime","delayFb","reverb","reverbSize","reverbDamp","drive","eqLow","eqHigh"});
    addSection("Arp", 3, {"arpRate","arpGate","arpOct"});
    addSection("1-Shot", 4, {"oneShotVol","synthVol","layerBlend","oneShotPitch"});
    addSection("Options", 5, {"velCurve","masterTune"});

    keyboard.setAvailableRange(36, 84);
    rebuildFilter(); showPreset(proc.currentPreset); setView(0);
}
GodParticleEditor::~GodParticleEditor() { stopTimer(); }
void GodParticleEditor::setView(int v) {
    view = v;
    pageTitle.setText(String(pageNames[v]) + (v == 1 ? " — Sound Design" : v == 6 ? " — GOD PARTICLE by Hazel Bandz" : ""),
                      dontSendNotification);
    resized(); repaint();
}
void GodParticleEditor::rebuildFilter() {
    filtered.clear();
    auto q = search.getText().toLowerCase();
    int exp = expBox.getSelectedId() - 2;
    for (int i = 0; i < kNumPresets; i++) {
        auto& pr = kPresets[i];
        if (exp >= 0 && pr.exp != exp) continue;
        if (q.isNotEmpty() && !String(pr.name).toLowerCase().contains(q)
            && !String(kCategories[pr.cat]).toLowerCase().contains(q)) continue;
        filtered.push_back(i);
    }
    pageStart = 0; presetList.updateContent(); presetList.repaint();
    infoLabel.setText(String(kNumPresets) + " sounds - " + String(kNumExpansions) + " expansions - "
        + String(kNumCategories) + " categories\nMultisample core ON - Auto OFF - Alive OFF - 40% default - very low CPU"
        "\nEDIT/FX/ARP/1-SHOT/OPTIONS/INFO: every control wired, section dice + padlocks, Randomize Everything on EDIT.",
        dontSendNotification);
}
void GodParticleEditor::showPreset(int i) {
    proc.loadPreset(i);
    auto& pr = proc.preset();
    presetLabel.setText(String(kArch[pr.arch].code) + "  " + pr.name + "   |   "
                        + kExpansions[pr.exp] + " / " + kCategories[pr.cat], dontSendNotification);
}
int GodParticleEditor::getNumRows() { return jmin(400, (int)filtered.size() - pageStart); }
void GodParticleEditor::paintListBoxItem(int row, Graphics& g, int w, int h, bool sel) {
    int idx = pageStart + row;
    if (idx < 0 || idx >= (int)filtered.size()) return;
    auto& pr = kPresets[filtered[(size_t)idx]];
    if (sel) g.fillAll(Colour(0xff173a7a));
    g.setColour(sel ? gold : txt); g.setFont(14.f);
    g.drawText(String(kArch[pr.arch].code) + "  " + pr.name, 8, 0, w - 16, h, Justification::centredLeft);
    g.setColour(dim);
    g.drawText(kCategories[pr.cat], w / 2, 0, w / 2 - 8, h, Justification::centredRight);
}
void GodParticleEditor::listBoxItemClicked(int row, const MouseEvent&) {
    int idx = pageStart + row;
    if (idx < (int)filtered.size()) showPreset(filtered[(size_t)idx]);
}
bool GodParticleEditor::isInterestedInFileDrag(const StringArray& f) { return f.size() > 0; }
void GodParticleEditor::filesDropped(const StringArray& f, int, int) {
    if (f.size() && proc.loadOneShot(File(f[0])))
        infoLabel.setText("One-shot loaded: " + proc.oneShotName + " (OSC A/B blend, own volume on 1-SHOT page)",
                          dontSendNotification);
}
void GodParticleEditor::timerCallback() { sparkle += .04f; repaint(); }
void GodParticleEditor::paint(Graphics& g) {
    g.fillAll(bg);
    const Image& skin = view == 0 ? artwork : view == 4 ? oneShotArt : soundDesignArt;
    if (skin.isValid()) g.drawImage(skin, getLocalBounds().toFloat());
    g.setColour(Colour(view == 0 ? 0x33050914 : 0xb3050914));
    g.fillRect(getLocalBounds());
    Random rnd(12345);
    for (int i = 0; i < 500; i++) {
        float x = rnd.nextFloat() * (float)getWidth(), y = rnd.nextFloat() * (float)getHeight() * .8f;
        float tw = proc.alive ? .6f + .4f * std::sin(sparkle * 3 + i) : .5f;
        g.setColour(Colour::fromHSV(.58f + rnd.nextFloat() * .12f, .55f, tw, .45f));
        g.fillEllipse(x, y, rnd.nextFloat() * 2.2f + .6f, rnd.nextFloat() * 2.2f + .6f);
    }
    if (view != 0) {
        g.setColour(panel);
        g.fillRoundedRectangle(getLocalBounds().reduced(8).toFloat(), 14.f);
        g.setColour(line);
        g.drawRoundedRectangle(getLocalBounds().reduced(8).toFloat(), 14.f, 1.5f);
    }
    if (view == 6) {
        g.setColour(txt); g.setFont(15.f);
        String info = "GOD PARTICLE by Hazel Bandz\n\n"
            + String(kNumPresets) + " presets / " + String(kNumExpansions) + " expansions / "
            + String(kNumCategories) + " categories\n"
            "MAIN: artwork interface, wide browser (max 400, Next = fresh list + auto-select),\n"
            "Category Dice (category only), Transform above Mutate/Mutate+ (endless, same key),\n"
            "Auto OFF next to Alive OFF, 40% default size (25-200% in OPTIONS).\n"
            "EDIT: OSC A/B/C + sub + FM + layers, filter, envelopes, LFO/mod, Quadzone,\n"
            "glide/character, macros, mixer — section dice + padlocks + Randomize Everything.\n"
            "FX: chorus, delay, reverb, drive, EQ.  ARP: arpeggiator + clip sequencer.\n"
            "1-SHOT: drag WAV/OGG/MP3 anywhere or Load button, OSC blend, separate volumes.\n"
            "OPTIONS: quality, multisample core/blend, velocity, tune, UI size.\n"
            "Warm caps: no screech, no tapping, no drums/percussion. Very low CPU.\n"
            "Multisamples are original in-engine renders, not recordings.";
        g.drawMultiLineText(info, 40, 150, getWidth() - 80);
    }
}
void GodParticleEditor::resized() {
    auto r = getLocalBounds().reduced(14);
    auto top = r.removeFromTop(40);
    title.setBounds(top.removeFromLeft(jmin(400, getWidth() / 2)));
    presetLabel.setBounds(top.removeFromLeft(jmax(180, getWidth() / 3)));
    prevBtn->setBounds(top.removeFromLeft(34)); nextBtn->setBounds(top.removeFromLeft(34));
    playBtn->setBounds(top.removeFromLeft(60));
    auto tabRow = r.removeFromTop(32);
    for (auto* t : tabs) t->setBounds(tabRow.removeFromLeft(84));
    autoBtn->setBounds(tabRow.removeFromLeft(88));   // Auto next to Alive
    aliveBtn->setBounds(tabRow.removeFromLeft(88));
    pageTitle.setBounds(tabRow);
    keyboard.setBounds(r.removeFromBottom(104));

    bool main = view == 0;
    presetList.setVisible(main); expBox.setVisible(main); search.setVisible(main);
    nextPageBtn->setVisible(main); catDice->setVisible(main);
    transformBtn->setVisible(main); mutateBtn->setVisible(main); mutatePlusBtn->setVisible(main);
    randAllBtn->setVisible(view == 1);
    uiScaleSlider.setVisible(view == 5);
    for (auto& it : items) { it.comp->setVisible(it.page == view); it.label->setVisible(it.page == view); }
    for (auto& s : sections) { s.dice->setVisible(s.page == view); s.lock->setVisible(s.page == view); }

    if (main) {
        buttons[buttons.size() - 1]->setVisible(false);
        buttons[buttons.size() - 2]->setVisible(false);
        auto diceRow = r.removeFromTop(30);
        catDice->setBounds(diceRow.removeFromLeft(90));
        infoLabel.setBounds(diceRow);
        auto mutRow = r.removeFromBottom(62);
        auto mutCol = mutRow.removeFromRight(160);
        transformBtn->setBounds(mutCol.removeFromTop(30)); // Transform directly above Mutate
        mutateBtn->setBounds(mutCol.removeFromLeft(80));
        mutatePlusBtn->setBounds(mutCol);
        // main knobs: left Filter, right Amp, bottom Master strip (items 0..9)
        auto left = r.removeFromLeft(120), right = r.removeFromRight(120);
        for (int i = 0; i < 3; i++) {
            auto c = left.removeFromTop(jmax(70, left.getHeight() / (3 - i)));
            items[(size_t)i].label->setBounds(c.removeFromTop(16)); items[(size_t)i].comp->setBounds(c);
            auto c2 = right.removeFromTop(jmax(70, right.getHeight() / (3 - i)));
            items[(size_t)(3 + i)].label->setBounds(c2.removeFromTop(16)); items[(size_t)(3 + i)].comp->setBounds(c2);
        }
        auto strip = r.removeFromBottom(92);
        for (int i = 6; i < 10; i++) {
            auto c = strip.removeFromLeft(jmax(90, strip.getWidth() / (10 - i)));
            items[(size_t)i].label->setBounds(c.removeFromTop(16)); items[(size_t)i].comp->setBounds(c);
        }
        auto browserTop = r.removeFromTop(34);
        expBox.setBounds(browserTop.removeFromLeft(getWidth() / 3));
        search.setBounds(browserTop.removeFromLeft(getWidth() / 3));
        nextPageBtn->setBounds(browserTop.removeFromLeft(100));
        presetList.setBounds(r);
        return;
    }
    // Non-main pages: section dice row, then control grid
    auto diceRow = r.removeFromTop(34);
    if (view == 1) randAllBtn->setBounds(diceRow.removeFromLeft(180));
    for (auto& s : sections) if (s.page == view) {
        s.dice->setBounds(diceRow.removeFromLeft(118));
        s.lock->setBounds(diceRow.removeFromLeft(58));
    }
    if (view == 5) { auto u = r.removeFromTop(36); uiScaleSlider.setBounds(u.removeFromLeft(320)); }
    if (view == 4 || view == 5) {
        // page action buttons live at end of buttons list
        for (size_t i = buttons.size() > 2 ? buttons.size() - 2 : 0; i < buttons.size(); i++) {
            bool show = (view == 4 && i == buttons.size() - 2) || (view == 5 && i == buttons.size() - 1);
            buttons[i]->setVisible(show);
            if (show) buttons[i]->setBounds(r.removeFromTop(34).removeFromLeft(420));
        }
    } else {
        buttons[buttons.size() - 1]->setVisible(false);
        buttons[buttons.size() - 2]->setVisible(false);
    }
    std::vector<Item*> pageItems;
    for (auto& it : items) if (it.page == view) pageItems.push_back(&it);
    if (!pageItems.empty()) {
        int cols = view == 1 ? 8 : 6;
        int rows = (int)((pageItems.size() + (size_t)cols - 1) / (size_t)cols);
        int cw = r.getWidth() / cols, ch = jmax(64, r.getHeight() / jmax(1, rows));
        for (size_t i = 0; i < pageItems.size(); i++) {
            Rectangle<int> cell(r.getX() + (int)(i % (size_t)cols) * cw,
                                r.getY() + (int)(i / (size_t)cols) * ch, cw, ch);
            pageItems[i]->label->setBounds(cell.removeFromTop(16));
            pageItems[i]->comp->setBounds(cell.reduced(4));
        }
    }
    infoLabel.setBounds(r.removeFromBottom(44));
}
