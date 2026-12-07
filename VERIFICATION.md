# Verification

Build 2 targets OP-1 field OS 1.7.3. The open-field checker validated the 177,104-byte pack, its card, symbols and relocation. It declares a listening audio stage, 128 KiB of working memory and zero stock patch sites. **SHA256SUMS** identifies the binary tested.

The project owner tested Hum on an OP-1 field, reported that Endless programmed and played back the phrase with the intended sustain, and approved build 2 for publication. The per-mode velocities below were measured offline. Hit training and the scale matrix also have offline coverage.

## Blackfin CPU

The release binary ran in op1emu's BF707 interpreter with synthetic receive buffers, a keyboard queue receiver and an open-field API fixture.

- The eye occupied a 480 × 48 strip at the top. The Inputs and menu ribbons matched at the same instant. Successive frames differed. The transparent mask left the stock gain readout clear.
- Clicking ochre opened the picker, selected Hum and opened its settings. Red returned through the menu.
- A 293.665 Hz input produced a D4 press and release on stock Inputs with a velocity of 127. After a reference piano-key press at 88, the same input reached the keyboard queue at 88 on Synth, Mixer and Shift + Endless. Each down and up carried an advancing 64-bit key timestamp. Switching the input source to line in produced no notes.
- With Hold enabled on Synth, D4 and G♯4 remained down through silence. A clap released both.

## Musical behavior

The host tests call the pack's normal frame, control and audio entry points. They passed with immediate and deferred keyboard delivery. The queued tests also passed address and undefined-behavior checks.

For a direct comparison, both builds received the same D4 tone at 10% of full-scale peak after a piano-key press at velocity 96. Build 1 sent no key on Inputs and sent velocity 40 on stock Synth and Shift + Endless. Build 2 sent velocity 96 followed by a key-up in all three views. The measurements describe events at the keyboard queue.

| Input or edit | Observed result |
| --- | --- |
| Live Hum with the sequencer off | The build 1 test on stock Inputs reproduced a missing key press. On build 2, the same quiet D4 generated one press and release on Inputs, Synth, Drum, Tape, Mixer and hosted Synth and Drum pages. The default velocity was 127, and each later attack matched the supplied reference key. |
| Hum Hold and silence | D4 and G♯4 remain held. A clap releases the mic chord. A piano key the musician has taken over keeps its own release. |
| Shift and an Endless input receiver | D4, F♯4, F♯4 produces separate D4, F4, F4 down/up pairs in D Hungarian Minor. Three connected syllables on F♯4 also produce three F4 presses and releases. |
| Two trained Hit slots sharing an output | Each hit toggles its slot. Only the last owner's release sends the key-up. |
| Scale and root | All 26,112 combinations of input note, root and scale agree with an independent nearest-note calculation. Hold can be switched independently. |
| Six recorded handclap or applause clips | Each releases a held D4. No note remains held after the clip or its tail. |
| Other inputs and loud playback | The detector ignores line, FM, USB, resampling, the master mix and the unused receive slots. The audio stage preserves both master channels. |
| Save and restore | Mode, Hold, scale, root, Hit bindings and a learned clap survive a round trip. A damaged settings image fails validation. |

The clips were ESC-50 recordings 1-104089-A-22, 1-105224-A-22, 1-110537-A-22, 2-25292-A-22, 3-130330-A-22 and 5-209989-A-22. The tests used each full recording at its original level as mono 44.1 kHz PCM. [ESC-50 source and recording credits](https://github.com/karolpiczak/ESC-50/tree/33c8ce9eb2cf0b1c2f8bcf322eb349b6be34dbb6)

## Reproducing the checks

Run the musical checks from the package root with a native C++17 compiler.

```sh
tools/check-offline.sh
```

With the listed open-field and op1emu source checkouts and a C compiler, run the released binary on the Blackfin interpreter.

```sh
python3 tools/check-blackfin.py --field /path/to/open-field --emulator /path/to/op1emu --pack mictrig.pack
```

The build pins open-field at `7a91c9da1b3341e4532d48eedd7fd2fa62005585` and open-xy at `f10f6bdc397b2766bb02ee68041687fcc478bdd1`. The interpreter check used op1emu at `c5ff14d65742455dcc167319b6bc1c03decb33a7`. The target compiler was built on Linux from the upstream Blackfin GCC source and patches listed in the README. The Apple Silicon rebuild script was shell-checked on Linux.
