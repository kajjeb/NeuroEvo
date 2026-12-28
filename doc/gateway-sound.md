# Gateway sound: a voice clip when a node joins

When a new player node joins the gateway over ESP-NOW, the gateway plays a clip.
Project 1 (this gateway): "A legendary Champion has entered the arena!"
Project 2 (BobNet gateway, later): "A Bob is born!"

The clip in the repo, `data/sounds/arrival_ttt.wav` (4.4 s, 140 KB), is kajjeb's pick from
`tools/hype_voices.sh`: the **stadium** style ("Ladies and gentlemen! A legendary Champion has entered the
arena!", fast and bright, with echo and a crowd roar), with the Piper voice `en_US-ljspeech-high`.
That voice is trained on the LJ Speech dataset, which is **public domain**, so the clip is free to use like the
MIT code. To change it, replace the file (below) and build again.

**Voice licenses matter here, because the repo is public.** Many Piper voices are trained on datasets with
restrictions. For example `en_US-ryan-high` (RyanSpeech) is CC BY-NC-SA 4.0: no commercial use, and anything
made from it must carry the same license, so a clip made with it must not go in this repo. Each voice's
license is on its MODEL_CARD at https://huggingface.co/rhasspy/piper-voices.

## How it works

- `lib/TttGateway` calls `nodeJoined` the first time a node's boot broadcast reaches the gateway. A node that
  reboots keeps its player slot and is **not** announced again; a refused third node is not announced either.
  Stand-in players added with `l` join like nodes, so they trigger the clip too (handy for testing).
- `lib/GatewaySound` (hardware-free, tested on the PC) reads the WAV header and queues clips, so two nodes
  joining a second apart get two full announcements.
- `src/gateway/Sound.h` holds the real speakers, chosen with `GW_SOUND`:

| GW_SOUND | Speaker | Used by |
|---|---|---|
| 0 | none | set `-DGW_SOUND=0` in `build_flags` to turn sound off |
| 1 | MAX98357A I2S amplifier board | `gateway`, `gateway_headless` (default) |
| 2 | the Cardputer's own speaker (M5Unified) | `gateway_cardputer` |

- The clip is built into the firmware (`board_build.embed_files` in `platformio.ini`): uploading the firmware
  uploads the clip. No SD card and no "Upload Filesystem Image" step.
- Playing runs in its own background task, so the gateway keeps refereeing while it talks.

## Wiring the MAX98357A to the N16R8

| MAX98357A | N16R8 |
|---|---|
| VIN | 5V |
| GND | GND |
| BCLK | GPIO 4 |
| LRC | GPIO 5 |
| DIN | GPIO 6 |
| SD | leave open (on; plays the average of left and right) |
| GAIN | leave open = 9 dB. To GND = 12 dB, to VIN = 6 dB |
| + and - | the speaker (4 or 8 ohm, up to 3 W). Never connect either side to GND |

Free pins checked against the gateway: the screen uses 3, 9, 14, 21, 45, 46, 47; touch 1, 2, 41, 42; the
octal PSRAM inside the module 35-37; flash 26-32; USB 19, 20. Check 4, 5 and 6 against your board's header
print before wiring. To use other pins, change `pins::kI2sBclk`, `kI2sLrc`, `kI2sDout` in `src/gateway/Sound.h`.

Volume: `GW_VOLUME` in `src/gateway/Config.h` (0..256, default 128 = half), plus the GAIN pin.

### On the display carrier

With the N16R8 plugged into the 2.8 inch carrier, use 5 female-to-male jumper wires from the carrier's pins to
the breadboard holding the amplifier. No soldering on the carrier.

| MAX98357A | Carrier |
|---|---|
| BCLK, LRC, DIN | G4, G5, G6 on the black side header (the column closest to the ESP32 board) |
| VIN | a red (5V) pin of the servo header (S1 to S4) |
| GND | a black pin of the servo header |

The speakers come with a small plug: cut it off to fit the wires in the amplifier's screw terminal.

## Serial commands

| Key | What it does |
|---|---|
| `a` | play the arrival clip now (test the speaker without a node) |
| `m` | sound on/off (until the next reboot) |

At boot the gateway prints the clip's length and format, for example
`[boot] sound: arrival clip 1180 ms, 16000 Hz, mono`, or a warning if the file is not a 16-bit PCM WAV.

## Making your own clip

Target format: **WAV, 16-bit PCM ("signed 16-bit"), 16000 Hz, mono**, a few seconds at most
(each second takes 32 KB of flash; the app has 6.25 MB). Other rates (22050, 44100) and stereo also play, but
use more flash. MP3 does not play: convert it first.

Save it as `data/sounds/arrival_ttt.wav` (same name, replace the current clip), then build and upload.
For Project 2 later, save "A Bob is born!" as `data/sounds/arrival_bob.wav` in the [Project 2 repository](https://github.com/kajjeb/Von-Neumann-probe-Bobiverse-).

### 1. Windows' built-in voices (free, offline, right format straight away)

Paste into PowerShell. It writes both files to the Desktop.

```powershell
Add-Type -AssemblyName System.Speech
$s = New-Object System.Speech.Synthesis.SpeechSynthesizer
$s.GetInstalledVoices() | ForEach-Object { $_.VoiceInfo.Name }   # shows which voices you have
# $s.SelectVoice("Microsoft David Desktop")                       # pick one from that list
$s.Rate = -1                                                       # a bit slower = more dramatic
$fmt = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(16000,
       [System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen,
       [System.Speech.AudioFormat.AudioChannel]::Mono)
$s.SetOutputToWaveFile("$HOME\Desktop\arrival_ttt.wav", $fmt)
$s.Speak("A legendary Champion has entered the arena!")
$s.SetOutputToNull()
$s.SetOutputToWaveFile("$HOME\Desktop\arrival_bob.wav", $fmt)
$s.Speak("A Bob is born!")
$s.SetOutputToNull()
$s.Dispose()
```

### 2. A free text-to-speech website

[TTSMaker](https://ttsmaker.com/): type the text, pick a voice, download. Then convert it in Audacity (below).
Read the site's and the voice's terms before putting the clip in this public repo.

### 3. Your own voice

Record it in Audacity with any headset microphone. No license question at all.

### Audacity: trim, add drama, export in the right format

1. File > Open (or record).
2. Select the silence at the start and end, press Delete.
3. Optional: Effect > Pitch and Tempo > Change Pitch (a few semitones down for an announcer voice);
   Effect > Delay and Reverb > Reverb (a large hall for the arena).
4. Effect > Volume and Compression > Normalize, peak -1 dB.
5. Tracks > Mix > Mix Stereo Down to Mono (if stereo).
6. Set the project rate to 16000 Hz (bottom-left box, or Audio Setup > Audio Settings).
7. File > Export Audio > WAV, encoding "Signed 16-bit PCM", 16000 Hz, Mono.

### Steam Deck (in the Ubuntu Distrobox): how the current clip was made

Piper is a free, offline neural voice program. Ubuntu blocks a plain `pip install`, so it goes in its own
Python folder (a "venv"). Run from the repository folder:

```bash
sudo apt install ffmpeg python3-venv
python3 -m venv ~/piper && source ~/piper/bin/activate
pip install piper-tts
python3 -m piper_tts.download_voices en_US-ljspeech-high          # public domain voice
python3 -m piper_tts -m en_US-ljspeech-high -f ~/raw_lj.wav -- "A legendary Champion has entered the arena!"
# arena announcer: slower and deeper (0.80; lower = deeper), an echo, full loudness, then 16 kHz mono 16-bit
ffmpeg -y -i ~/raw_lj.wav -af "asetrate=22050*0.80,aresample=16000,aecho=0.8:0.6:90:0.35,loudnorm" -ac 1 -ar 16000 -sample_fmt s16 data/sounds/arrival_ttt.wav
ffplay -autoexit -nodisp data/sounds/arrival_ttt.wav               # listen once before flashing
```

**Hyped versions to choose from:** `bash tools/hype_voices.sh` makes four styles in `~/voices/hype/`
(stadium announcer, tournament announcer, and two action-hero lines), each with compression, echo and a crowd
roar made from filtered noise. Listen with
`for f in ~/voices/hype/*.wav; do echo "$f"; ffplay -autoexit -nodisp -loglevel quiet "$f"; done`,
then copy the one you like over `data/sounds/arrival_ttt.wav`. Clips with the crowd are 4-5 s (about 150 KB).

`22050` is the rate Piper (and espeak) write; for a file from elsewhere, `ffprobe file` shows its rate.
A robotic alternative with no voice model at all: `sudo apt install espeak-ng`, then
`espeak-ng -v en-us -s 130 -p 30 -w ~/raw.wav "A legendary Champion has entered the arena!"` and the same ffmpeg line.

## Why this option

Compared in the research before coding (2026-12-07): an I2S amplifier is three wires, clean sound and needs
only Espressif's own driver. A DFPlayer Mini (SD card) uses LGPL libraries and its clone chips differ; PWM
through the LEDC is buzzy and the S3 has no DAC; ESP8266Audio and arduino-audio-tools are GPL-3.0, which does
not fit this MIT repo.

## Checked on the boards

- 2026-12-08, Cardputer (`gateway_cardputer`, through its own speaker): the clip plays at boot, on `a` and when each node joins. Clip now the stadium announcer (gateway 1.6.3).
- 2026-12-27, N16R8 ADAC on the 2.8 inch display carrier (`gateway` 1.9.1): the clip plays on `a` through the
  MAX98357A (Espressif's I2S driver), wired as in "On the display carrier".
- Built on the Steam Deck 2026-12-07 (platform espressif32 9.0.0, Arduino-ESP32 4.0.0 on ESP-IDF 5): all 74
  native tests pass; `gateway`, `gateway_headless` and `gateway_cardputer` build with no warnings in this code.
  The I2S code also keeps the older ESP-IDF 4 driver path for Arduino-ESP32 2.x.
- On ESP-IDF 5, if another library also uses the old I2S driver, ESP-IDF stops at boot with a "driver_ng"
  conflict message. Not expected with this project's libraries; if the boot log shows it, tell Claude.
