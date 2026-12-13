# Synth Feature Survey: Serum, Vital, Diva, Pigments, Massive X, Sylenth1, Hive 2, Omnisphere, Phase Plant

Scope: oscillators, filters, modulation, FX, and "smart" features (macros, randomize, morph, preset browsing, AI/tagging).
Source: compiled from prior knowledge, not re-verified against vendor pages in this pass. Version-specific counts (voice counts, mod slot numbers, FX lists) should be checked against current manuals before being quoted externally.

---

## 1. Serum (Xfer Records)

- **Oscillators:** Two wavetable oscillators (A, B) with warp modes (sync, FM, bend, mirror, etc.), unison, plus a sub oscillator and noise. Any WAV can be dropped in as a wavetable; the built-in wave editor handles frame editing.
- **Filters:** Two filters, switchable serial/parallel routing. Types include classic LP/BP/HP/notch-style models, formant, comb, and vocal modes. Drive and cutoff/resonance are core controls.
- **Mod system:** Three LFOs, three envelopes (amp plus two general), random/velocity/keytrack sources, and four macros. Drag-and-drop modulation with inline mod-amount handles. Strong visual matrix, one of the reasons it became the reference UI.
- **FX:** Roughly ten inserts in a fixed-order chain: distortion, EQ, chorus, flanger, phaser, delay, reverb, compressor, and others.
- **Smart/unique:** Wavetable-as-file workflow (drag audio in, the community ecosystem of wavetables is huge). Macros are simple (four knobs, each with multiple targets). Preset browser with tags and categories; no built-in AI tagging. Its moat is sound-design convention and third-party wavetables, not automation.

## 2. Vital (Matt Tytel, free basic tier, paid Pro)

- **Oscillators:** Three wavetable oscillators with unison and spectral morph, a sample oscillator, and a noise source. Wavetables are editable and importable.
- **Filters:** Multiple filter voices with ladder/analog-style and digital/formant/comb modes; filter routing with drive and a dedicated filter-envelope path.
- **Mod system:** Several LFOs (including random), several envelopes, and a drag-and-drop modulation matrix with per-connection visual feedback on the modulated parameter. Modulation is the centerpiece of the UI.
- **FX:** Built-in chain covering distortion, chorus, phaser, flanger, delay, reverb, compressor, EQ, plus beat-repeat and other performance-oriented effects.
- **Smart/unique:** Spectral morph on wavetables, a visible modulation layer that shows where every source is wired, and a free tier that removed a huge barrier to entry. Preset browser with tags. No AI tagging.

## 3. Diva (u-he)

- **Oscillators:** Analog-modeled VCO with saw, pulse, triangle, sine, and sub. Oscillator behaviour is modeled on specific classic hardware (Minimoog-, Prophet-, Oberheim-, Jupiter-style sources), with detune and drift characteristic of u-he.
- **Filters:** Multiple filter models (Moog-ladder, diode, transistor/OTA-style, Oberheim/Prophet/Jupiter-style topologies). The filter is the main reason to choose Diva.
- **Mod system:** Three-ish LFOs, envelopes, and a flexible modulation matrix with an emphasis on tying modulators to parameters with many slots.
- **FX:** Effects chain covering chorus, delay, reverb, distortion, EQ, and filtering; the chain is simpler than Phase Plant or Omnisphere.
- **Smart/unique:** Hardware-circuit-level modeling (the "why it sounds like the real thing" pitch). Preset browser with tags. Heavy CPU load compared to digital synths; no AI.

## 4. Pigments (Arturia)

- **Oscillators:** Multiple engines per layer: wavetable, virtual analog, sample, and additive/harmonic-style sources, plus noise.
- **Filters:** Two filters per voice with a large set of models (Moog-, diode-, SVF-, formant-style). Good balance between analog flavour and digital editing.
- **Mod system:** Four macros, LFOs, random, envelopes, and a drag-and-drop matrix. The 2D "Scan" modulator is a unique control source that moves along a path and can drive many parameters.
- **FX:** Full chain (chorus, delay, reverb, distortion, EQ, compressor, and others).
- **Smart/unique:** The 2D morph pad and Scan are the signature features; the morph pad maps four sources to a single gesture. Preset browser with search and tags. Sound-matching and AI-assisted tagging are not core features as of my knowledge; verify current release notes.

## 5. Massive X (Native Instruments)

- **Oscillators:** Three oscillators with wavetable and sample-style sources, unison, and sub. Wavetable selection is via NI's wavetable library and import.
- **Filters:** Two filters with a set of classic and digital types (LP/BP/HP/notch, ladder-style, formant-style). Filter routing is fixed-ish compared with Serum's serial/parallel switch.
- **Mod system:** LFOs, envelopes, and macros with a matrix. The matrix is more constrained than Serum's drag-and-drop UI.
- **FX:** Standard chain (distortion, chorus, delay, reverb, phaser, EQ, compressor).
- **Smart/unique:** Strong factory library and preset-browser categorization designed around genre and sound type. Browsing by "sound type" is well-executed. Deep integration with NI's ecosystem and Komplete Kontrol.

## 6. Sylenth1 (LennarDigital)

- **Oscillators:** Three VCO-style oscillators with saw, square, triangle, and sine shapes, pulse-width control, sub, and noise. Analog-flavoured, no wavetable focus.
- **Filters:** Filter with several modes (LP, HP, BP, notch, and drive variants). Filter drive is a major sonic feature.
- **Mod system:** Two LFOs, envelopes, velocity/keytrack, and a modulation matrix with drag-and-drop style routing.
- **FX:** Delay, reverb, chorus, distortion, phaser, flanger, EQ. Simpler than the modern wavetable players.
- **Smart/unique:** A long-standing, lightweight CPU profile and a very sound-specific "Sylenth sound" (trance, EDM). Preset browser with categories. No AI or morphing features.

## 7. Hive 2 (u-he)

- **Oscillators:** Multiple oscillators (two or three, depending on version) with wavetable-style waveforms, sub, and noise. The oscillator set is more modest than Pigments or Phase Plant.
- **Filters:** Multi-mode filter with LP/BP/HP-style types and a drive stage. Filter character is the main differentiator with its own tonal signature.
- **Mod system:** LFOs, envelopes, and a matrix. Emphasis on fast, musical control rather than deep patching.
- **FX:** Chorus, delay, reverb, distortion, phaser, flanger, and EQ. Clean, short chain.
- **Smart/unique:** Known for good factory presets and a clear, low-clutter UI. Preset browser with tags. No AI tagging. Its character is more "instant good sound" than deep patching.

## 8. Omnisphere (Spectrasonics)

- **Oscillators:** Sample- and synthesis-based. Layers draw from a very large sound library (sampled and synthesized sources), not just classic oscillators. Synthesis engines include wavetable, virtual-analog and granular-style layers.
- **Filters:** Multiple filter types per layer (LP/BP/HP, formant-style and others), with per-layer routing.
- **Mod system:** Matrix with LFOs, envelopes, and XY-style controls. Modulation depth is high, but the UI is dense.
- **FX:** Very large effects library, including spatial, delay, reverb, and creative effects.
- **Smart/unique:** The largest preset library of any synth here, with tag-based search and "smart" browsing that groups presets by character. Sound design is less about raw oscillators and more about curated layers and a massive sample set. This is the closest existing product to "AI-assisted browsing," but its search is mostly metadata and curation rather than model-driven. Verify current versions for any AI search features.

## 9. Phase Plant (Kilohearts)

- **Oscillators:** Modular, "snapin" based. Sources include analog-style waves, wavetable, sampler, noise, and sub. Layering several sources in one patch is normal.
- **Filters:** Multiple filter snapins (ladder, state-variable, comb, formant-style). Routable in any order.
- **Mod system:** Highly flexible. Modulators (LFO, envelope, random, MIDI-based, and others) can be placed anywhere; the modulation routing is more like a modular graph than a fixed matrix.
- **FX:** Large snapin effects library (distortion, chorus, delay, reverb, phaser, flanger, EQ, and creative effects) with a "Mix" stage per layer.
- **Smart/unique:** Most flexible architecture of the nine. Snapin design lets users build their own signal path. Preset browser with tags. Its complexity is the main barrier; there is no built-in AI tagging.

---

## Cross-synth summary

| Synth | Osc style | Filter depth | Mod UI | Signature smart feature |
|---|---|---|---|---|
| Serum | Wavetable (drop-in files) | Good, serial/parallel | Drag-and-drop matrix | Wavetable ecosystem |
| Vital | Wavetable + spectral morph | Good | Visual matrix | Spectral morph, free tier |
| Diva | Analog-modeled VCO | Excellent (hardware models) | Matrix | Circuit modeling |
| Pigments | Multi-engine | Good | Matrix + 2D Scan | 2D morph pad |
| Massive X | Wavetable + sample | Good | Constrained matrix | Sound-type browsing |
| Sylenth1 | Analog VCO | Good (drive) | Basic matrix | Light CPU, genre sound |
| Hive 2 | Modest set | Good | Basic matrix | Instant musical sound |
| Omnisphere | Sample + synthesis | Good | Dense matrix | Huge library, tag search |
| Phase Plant | Modular snapins | Modular | Modular graph | Build-your-own signal path |

---

## Top 15 features worth building in an original lightweight synth

1. **Wavetable oscillator with drag-in audio** (single-cycle or multi-frame WAV import), with a basic frame editor.
2. **Four to eight macros** with multi-target mapping and per-target curves.
3. **Drag-and-drop modulation matrix** with inline depth handles and visible modulation ranges on the target knob.
4. **2D morph pad** that blends four sources or four presets.
5. **Randomize with locks and constraints** (per-section randomize, lock individual params, and bounded ranges).
6. **Preset browser with tags, search, and "similar" sort** based on parameter distance, not just tags.
7. **Patch variation generator** ("mutate" a preset within a user-defined amount).
8. **Audio-to-patch sound matching** as a stretch goal: estimate oscillator/filter settings from a short recording.
9. **Unison with visible spread and detune** (per-voice display, stereo width control).
10. **A/B snapshot with undo history** for every parameter change.
11. **Per-voice scope / oscilloscope and spectrum** that reflects the live signal path.
12. **FX chain presets** that can be swapped independently of the synth patch.
13. **MIDI learn for macros** with a mapping list that can be exported.
14. **CPU meter and quality switch** (oversampling on/off, voice count display).
15. **Simple step/arp sequencer** tied to the modulation system so rhythmic modulation is one click.

---

## Smart features that don't exist yet or are weak in these synths

- **Natural-language preset search** ("warm pad with slow attack and light chorus"). Current browsers rely on tags and folders; semantic search is weak or absent across the set.
- **Sound matching from audio** that returns an editable patch rather than a sample. Almost none of the nine do this well.
- **Preset interpolation across whole patches** (morph between two full presets, not just wavetable frames). Only partial support exists in a few synths.
- **Learned macros**: macros that adapt to what the user edits most, suggesting useful groupings.
- **Auto gain-staging and aliasing warnings** that tell the user when a patch is clipping or aliasing, and suggest a fix.
- **Context-aware randomize** that respects key, scale, and tempo, not just random values inside ranges.
- **Parameter explanation** ("this filter is removing highs because cutoff is low and resonance is high"), which would help learning.
- **Collaborative tagging and rating** that feeds back into the browser, rather than tags being author-only.
- **Patch diff** between two presets, showing which parameters changed and why the sound differs.
- **Mod-matrix auto-cleanup** (detect unused or conflicting routings and offer to simplify).
