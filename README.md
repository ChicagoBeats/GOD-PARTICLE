# GOD PARTICLE by Hazel Bandz — VST3 + Standalone Source
Windows 8 (and 7) compatible: JUCE 7.0.12, _WIN32_WINNT=0x0601, static /MT runtime.
Builds x64 and Win32 VST3 + Standalone.exe via GitHub Actions
(.github/workflows/build-windows.yml) or locally:
  cmake -B build -A x64 && cmake --build build --config Release
  cmake -B build32 -A Win32 && cmake --build build32 --config Release
Everything is in Source/ (PluginProcessor, PluginEditor, GodParticlePresets.h).
9,836 presets / 72 expansions / 233 categories, extracted from the live synth.
Wide browser (max 400, Next = fresh list + auto-select), Filter/Amp modifiers,
Master Filter/Delay/Reverb/Output, EDIT/FX/ARP/1-SHOT/OPTIONS tabs, Auto OFF
next to Alive OFF, 40% default UI (25-200%), multisample-style core, warm caps,
no drums/percussion/tapping/screech, drag-drop one-shot WAV/OGG/MP3 blend.
Honest limits: source/preset verified here; full JUCE compile happens on
GitHub Actions (first real compile) — send the log for exact-line fixes.
Multisamples are original in-engine renders, not recordings. Sound/CPU/Win8
loading verdict is on your machine/DAW.
Update: exact artwork interface (Source/artwork.jpg embedded as BinaryData,
drawn as full faceplate), Category Dice (random within current category
only), Transform above Mutate/Mutate+ (endless same-preset/same-key core
rebuild), 12 section randomizers + Randomize Everything, warm caps
cutoff<=4200/res<=1.6/drive<=.14, no screech/tapping/drums.
