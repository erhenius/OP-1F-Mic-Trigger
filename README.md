# OP-1F-Mic-Trigger

Play the Field with your voice or a percussive sound. On **Inputs**, the eye looks through a torn ribbon at the top of the screen. The green light scans behind the glass and faces forward when a note starts. Choosing **Hum** or **Hit** arms the microphone and opens that mode’s settings.

**First public release · v0.1.0 · pack build 2.** The project owner tested Hum on an OP-1 field and approved this build for publication. The controls below describe the shipping version.

![Hum tracking notes on the Field settings screen, rendered from the pack](docs/hum.gif)

## Install and play

Requires **OP-1 field OS 1.7.3** with open-field and a level 6 or newer base. Download **mictrig.pack**, connect your Field and choose **+** in the open-field installer. Select the pack, send the change and confirm the installation on the Field. [Download the pack](https://github.com/erhenius/OP-1F-Mic-Trigger/releases/download/v0.1.0/mictrig.pack) · [Open the installer](https://lap0573.github.io/open-field/)

Open **Inputs** with **Shift + Input**. Select the built-in mic and click the **ochre** encoder to open the eye. Turn **blue** to choose a mode and click **ochre** to open its settings. **Red** goes back one level. Music input stays armed when you close the menu. Choosing **Off** releases mic-held notes and disarms it.

| Control | What it does |
| --- | --- |
| Hum | Whistling or singing plays a note. Hum takes its velocity from the last piano-key press the pack observed. It starts at 127 after boot. Separate syllables can articulate the same pitch again. |
| Hum with Hold | Each new pitch stays down. A clap releases the notes the mic owns. Hum settings include an optional **Teach my clap**. |
| Hit | In **Hit sound map**, select an empty slot, make the sound, then press the piano key it should play. Up to eight sounds can be learned. Select a filled slot to change its key or relearn its sound. |
| Hit with Hold | One hit holds its slot. The next matching hit releases it. Two slots mapped to the same output each retain their own hold. |
| Scale lock | Choose one of 12 roots and 17 scales. Lock applies in both modes with Hold on or off. Equally near scale tones resolve upward. |
| Hum settings | Turn ochre on **Pitch lock** to steady pitch detection or on **Transpose** to move the recognized note. |
| Endless | On the enabled synth Endless screen with latch off, holding Shift makes recognized notes send individual piano-key presses and releases, including with Hold enabled. |
| Live play | With the sequencer off, recognized notes go to the piano-key queue on Synth and Drum, including hosted instrument pages. The stock Inputs, Tape and Mixer screens also accept mic-generated keys. |
| Finger | With Finger selected, mic-generated presses and releases follow the active player's keyboard bindings. |

Mic Trigger uses the current two-octave keyboard range. A recognized pitch outside that range moves by octaves into it, keeping the scale degree. The eye page shows the input and output pitches or the held chord. Modes, scale, root, Hit maps, custom clap and Hum settings are saved on the Field.

The pack reads the built-in microphone independently of the stock monitor setting. Selecting line in, USB, radio, resampling or a headset mic pauses recognition and releases mic-held notes. A cable in the line input can make the Field select line in. The menu displays the selected source. Loopback can stay installed. Its blue and gray clicks stay available on the Inputs screen.

## Try Hum

1. Select the built-in mic and **Hum**. Leave **Hold** off for this first phrase.
2. Select a sustained Synth sound and switch the sequencer off. Play and release a piano key, then hum that pitch softly. Listen for the same attack level and a release when you stop humming.
3. Switch to Endless and enter one short note and one sustained note with Shift held and latch off. Play the phrase back and compare the two note lengths.

## Scale presets

Major, Natural Minor, Dorian, Phrygian, Lydian, Mixolydian, Locrian, Major Pentatonic, Minor Pentatonic, Minor Blues, Harmonic Minor, Melodic Minor (ascending), Phrygian Dominant, Double Harmonic Major, Hungarian Minor, Whole Tone, and Diminished Half-Whole.

## Verification and source

The [verification record](VERIFICATION.md) covers the hardware report and offline tests. For a source rebuild on Apple Silicon, **tools/rebuild-mac.sh** uses the pinned public SDKs and writes **out/mictrig.pack**. The ready-to-install binary is at the top of this package.

- The Field pack, keyboard ownership, controller and UI are in **native/**. The listening stage copies the two microphone channels from completed receive blocks. Pitch analysis and screen rendering run on the display thread. The adapter sends musical gestures through the native keyboard event queue.
- **art/eye.png** supplies the eye artwork. **art/scan_layers.py** defines the gaze and glass motion. **art/bake.py** exports the textures and the profiles of the torn edges. Inputs and the menu draw the same 480 × 48 ribbon with transparent pixels around the tear.
- The recognizer comes from Eren's Mic Trigger. Pitch tracking incorporates kristapskristaps' Auto Tune work. The original notices are in **licenses/** and **native/core/pitch_tracker.hpp**. [Mic Trigger](https://github.com/erhenius/OP-XY-Mic-Trigger) · [Auto Tune](https://github.com/kristapskristaps/xy-machines/tree/autotune-v0.2.2/extensions/autotune)
- The public keyboard queue and map are documented in the Endless MIDI pack. Mic Trigger uses its own producer for that queue. [Keyboard interface](https://github.com/hooligan333/open-field-endless-midi/blob/cdb587f5a22f3922c1f38fb9f126c3e746f972e8/source/endless_midi.cpp)
- The source selector, completed audio buffers and their channel assignments are documented by the Field emulator project. Mic Trigger reads the microphone channels and leaves the stock monitor and audio mix under the player's control. [Audio interfaces](https://github.com/atticusmas/op1emu/blob/c5ff14d65742455dcc167319b6bc1c03decb33a7/research/knowledge/os/audio.md)
- **native/arithmetic.o** contains the target GCC integer arithmetic routines. It works on every build host. **tools/make-arithmetic.sh** reproduces it from a BF707 libgcc built from the pinned GCC source with the open-xy code-generation fix. [GCC source](https://github.com/deanm1278/blackfin-plus-gnu/tree/e4408a15b9be6cd911283f103a1a3f69e9a6b8c0) · [SDK patches](https://github.com/etcetc000/open-xy/tree/f10f6bdc397b2766bb02ee68041687fcc478bdd1/tools/gcc/patches)

The project is distributed under the GNU GPL v3. The included third-party notices cover the SDK components and GCC runtime. [Project license](LICENSE) · [Third-party notices](licenses/)
