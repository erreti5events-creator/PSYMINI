# PsyMini v3 HITECH — VST3 synth (Cubase / macOS)

Synth ibrido stile Vital / Serum 2 per psytrance hi-tech.

## Build
Carica TUTTI i file nella radice del repository, inclusa la cartella nascosta `.github`
(nel Finder: Cmd+Shift+. per vederla). GitHub Actions produce l'artifact `PsyMini-VST3-mac`.

## Installazione
1. Copia `PsyMini.vst3` in `/Library/Audio/Plug-Ins/VST3`
2. `sudo xattr -rd com.apple.quarantine /Library/Audio/Plug-Ins/VST3/PsyMini.vst3`
3. Cubase: Studio > VST Plug-in Manager > Rescan

## Come si usa
- MODULATORS (colonna sinistra): trascina una sorgente su qualsiasi knob con anello -> nasce la modulazione.
  Tasto destro sul knob = quantita (+/-15..100%) o rimuovi. Tutto e anche nella pagina MATRIX (16 slot).
- OSC 1-3: ognuno puo essere Analog, Wavetable (8 warp), Spectral (9 deformazioni dello spettro:
  Stretch, Shift, LP/HP spettrale, Comb, Odd/Even, Formant, Phase Disperse, Smear) o Granular
  (Size, Density, Spray, Jitter, Spread). LOAD carica un WAV: wavetable formato Serum o sample lungo
  (fino a 30 s) da usare nel granulare.
- LFO: disegna la forma (click = punto, trascina, tasto destro/doppio click = elimina, Shift = snap Y),
  griglia 4-32, preset SIN/TRI/SAW/SQR/GATE/RND, modalita STEP per trance gate, tipi S&H e Smooth Random.
- SEQ: arpeggiatore, step sequencer (nota in gradi di scala, gate, accent, slide, probabilita, mod lane),
  modalita Generative, 15 scale, Key Lock.
- FX: distortion, chorus, phaser, delay ping-pong a tempo, reverb.

Note: lo Spectral usa la posizione a livello globale (LFO, macro, mod wheel); l'AMOUNT e modulabile per nota.
I progetti salvati con v1/v2 non sono compatibili (parametri riorganizzati).
