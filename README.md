# Transfusion: Acoustic Pickup Enhancer

A Castle Danger Music Company insert effect (VST3 / AU, built with JUCE). It takes an acoustic guitar recorded through a piezo or other pickup and gives it back its body, air and room.

What each control does is in [controls.txt](controls.txt).

## How it works
1. **Quack** (`Engine.h`): a dynamic cut around 1.9 kHz. Its threshold follows the usual strength of that band (its 40th percentile), so it works at any level and only acts when the band jumps out.
2. **Pick**: compares a fast and a slow envelope above 1.2 kHz and pulls the difference down.
3. **Body**: convolution with the chosen guitar. The pickup correction, Mic Position and Air are baked into the same response.
4. **Room and Width**: a 0.45 s synthesized stereo room. Width adds a side signal that cancels in mono.
5. **Level Match**: works out how loud each response makes a typical pickup track, then learns the difference on yours.

**The guitars** (`Bodies.h`) are calculated: the direct sound plus a decaying ring for the air resonance, two main top resonances and about a hundred small ones above them. No recordings are used. The numbers are the ones from the web test page.

**Latency:** none. The first 64 samples of each response run as a plain FIR, the rest through partitioned FFTs (`Convolver.h`). New responses are built on a background thread and crossfaded in. During a bounce they are built in line, so a bounce with automation is the same every time.

## Tests
- `transfusion_engine_test`: the sound engine without JUCE. CI runs it on every push. `transfusion_engine_test in.f32 out/` also renders a raw 48 kHz mono float file through every guitar.
- `TransfusionWindowTest` (Linux with Xvfb, not in CI): the preset menu, every preset against every knob, saving and loading, your own IR, identical bounces. Pass it a folder to save pictures of the window.

## Builds
Every push to `main` builds and test-installs a universal macOS installer (`.pkg`) and a Windows installer (`.exe`), and puts them on the `downloads-macos` and `downloads-windows` branches. The Windows one is unsigned. The macOS one is signed and notarized once these repository secrets are set, the same ones the other Castle Danger plugins use: `MACOS_CERT_APP_P12`, `MACOS_CERT_INSTALLER_P12`, `MACOS_CERT_PASSWORD`, `NOTARY_KEY_P8`, `NOTARY_KEY_ID`, `NOTARY_ISSUER_ID`.

## Pictures
`Assets/guitar00.jpg` to `guitar11.jpg` are the guitars over the Castle Danger crest, in the order of `Bodies.h`; `guitar12.jpg` is the crest alone. The guitars were drawn by code, with no maker's logo or design on them.
