#!/bin/bash
# Makes hyped arena announcements in ~/voices/hype/ to listen to and pick from (doc/gateway-sound.md).
# Run from anywhere: bash tools/hype_voices.sh   (another voice: V=en_US-john-medium bash tools/hype_voices.sh)
# Needs the Piper venv (~/piper), the voice downloaded into ~/piper-models, and ffmpeg.
# The styles are inspired by arena and tournament announcers; they use stock voices, not copies of real people.
# TTS_TEST=some.wav skips Piper and uses that file instead (to test the ffmpeg part).
source ~/piper/bin/activate
mkdir -p ~/piper-models ~/voices/hype
cd ~/piper-models
V=${V:-en_US-ljspeech-high}        # voice (ljspeech is public domain); any Piper voice name works
[ -n "$TTS_TEST" ] || python3 -m piper_tts.download_voices "$V" >/dev/null 2>&1   # fetches it once if missing

# clip NAME "TEXT" PITCH TEMPO "EFFECTS" CROWD
#   PITCH < 1 = deeper (and slower), TEMPO > 1 = faster, CROWD = crowd roar volume (0 = none)
clip() {
  if [ -n "$TTS_TEST" ]; then cp "$TTS_TEST" /tmp/h.wav; else
    python3 -m piper_tts -m "$V" -f /tmp/h.wav -- "$2" || return; fi
  r=$(ffprobe -v error -show_entries stream=sample_rate -of csv=p=0 /tmp/h.wav)
  d=$(ffprobe -v error -show_entries format=duration -of csv=p=0 /tmp/h.wav)
  L=$(awk "BEGIN{print $d/($3*$4)}")            # voice length after pitch and tempo
  C=$(awk "BEGIN{print $L+1.2}")                # crowd runs a bit longer than the voice
  F=$(awk "BEGIN{print $L-0.3}")
  ffmpeg -y -loglevel error -i /tmp/h.wav -f lavfi -i "anoisesrc=color=pink:amplitude=0.5:duration=$C" \
    -filter_complex "[0]asetrate=$r*$3,aresample=16000,atempo=$4,$5[v];\
[1]aresample=16000,highpass=f=300,lowpass=f=2500,tremolo=f=4:d=0.4,afade=t=in:d=0.5,afade=t=out:st=$F:d=1.5,volume=$6[c];\
[v][c]amix=inputs=2:duration=longest:normalize=0,loudnorm" \
    -ac 1 -ar 16000 -sample_fmt s16 ~/voices/hype/${1}_${V}.wav && echo "made ~/voices/hype/${1}_${V}.wav"
}

# 1. Stadium announcer style: fast, bright, punchy, big crowd
clip stadium "Ladies and gentlemen! A legendary Champion has entered the arena!" 1.05 1.12 \
  "acompressor=threshold=0.1:ratio=4:makeup=2,aecho=0.8:0.5:60:0.3" 0.45
# 2. Martial-arts tournament announcer style: dramatic pause, deeper, stadium echo
clip tournament "Attention, everyone! A legendary Champion... has entered the arena!" 0.92 1.0 \
  "acompressor=threshold=0.1:ratio=4:makeup=2,aecho=0.8:0.7:120|240:0.4|0.25" 0.35
# 3. Action-hero style, short and cool: very deep, slow, close
clip hero_back "The legendary Champion... is back." 0.70 1.15 \
  "acompressor=threshold=0.1:ratio=6:makeup=3,aecho=0.8:0.4:40:0.2" 0.15
# 4. Action-hero style, shouting orders: deep, loud, urgent
clip hero_arena "Get to the arena! Now! The legendary Champion is here!" 0.74 1.25 \
  "acompressor=threshold=0.05:ratio=8:makeup=4,aecho=0.8:0.5:50:0.25" 0.4
ls -l ~/voices/hype
