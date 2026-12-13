# Synth preset formats: Xfer Serum and u-he Diva

Research note. Sources were checked with web search and fetch on 2026-12-12. Where a claim comes from my own background knowledge and not from a fetched source, it is marked **[unverified, background]**.

## 1. Xfer Serum

### 1a. Serum 2 `.SerumPreset` (verified from project README)

Source: https://github.com/KennethWussmann/serum-preset-packager (README, fetched).

Layout as stated in the README:

- Part 1, header + metadata:
  `b"XferJson\x00"` + `uint64_le(len(json))` + JSON bytes
- Part 2, payload:
  `uint32_le(len(cbor))` + `uint32_le(2)` + one zstd frame containing the CBOR bytes

So: the metadata is plain JSON, the payload is **zstd-compressed CBOR**. The README does not mention MessagePack.

Readable vs opaque:

- Readable: the JSON header/metadata and, after zstd decompression, the CBOR tree can be decoded with generic tools.
- Opaque or unclear: the README says the meaning of the CBOR fields is not documented ("what are valid properties is unknown"). The author recommends discovering fields by unpacking many presets and comparing them. I did not find a published field-to-parameter map (e.g. which key is Osc 1 wavetable position) in the sources I read.
- The tool can unpack to JSON, edit, and repack. The README says it also handles other Serum 2 extensions (e.g. `.XferArpBank`) and explicitly does **not** support legacy `.fxp`.
- Gist by 0xdevalias (https://gist.github.com/0xdevalias/135a18e979ac8e302ebbc700a50a8d74) says the author "basically figured out completely" the Serum 2 format and that a TypeScript port, `node-serum2-preset-packager`, exists.

Open-source parsers found:

- `serum-preset-packager` (Kenneth Wussmann): CLI, Serum 2 preset to JSON and back. License not visible in the fetched content; check the repo before reuse.
- `node-serum2-preset-packager`: TypeScript port, mentioned in the gist above.
- `PySerum` (https://github.com/ThatMajd/PySerum): appeared in search results; I did not fetch it, so I cannot say what it covers.
- `serum2vital` (https://github.com/btesser/serum2vital/releases): appeared in search results, not fetched. Its name suggests conversion to Vital presets; not verified.

Not verified: I did not confirm a specific parameter list (names, ranges) for Serum 2 in any source.

### 1b. Serum 1 `.fxp`

- Serum 1 presets are VST2 FXP files (see section 3). The gist above says the author had **not** fully worked out the Serum 1 format: there is a Kaitai Struct attempt (`vst_fxp.ksy`), a Python extractor, and parameter lists, but the wavetable data and payload were still open.
- I did **not** confirm that Serum 1 `.fxp` files carry the `XferJson` header. That is an assumption to test on real files, not a fact from the sources.
- Parameter names for Serum 1 exist in community gists but I did not verify a canonical list.

## 2. u-he Diva `.h2p` / `.fxp`

### 2a. What is verified

- The Diva manual (https://manualmachine.com/uhe/diva/17903499-user-manual, fetched) says:
  - the default save format is `.h2p`, described as cross-platform compatible;
  - `.h2p extended` is the same format but allows per-line comments;
  - with Diva loaded as VST2 there is also a `.nksf` option (NKS chapter);
  - third-party soundsets go in the User folder.
- The manual labels controls by their printed UI names: TRANSPOSE, CUTOFF, RESONANCE, PW, Depth Mod. Some labels change with module type (e.g. a knob "NO MOD" can become "LFO 2"). It does not give a formal key-naming scheme.
- The u-he preset randomizer README (https://app.unpkg.com/u-he-preset-randomizer@1.2.0/files/README.md) says the tool randomizes per section (e.g. "the entire OSC1 together"), so `.h2p` has section-level grouping, but it does not list section or key names. It also says a "binary section" exists that the tool "cannot really parse or modify."

### 2b. What is NOT verified

- I could not confirm that `.h2p` is plain `key=value` text, nor the exact key format. The user's example keys (`VCO1:Shape`, `VCF1:Cutoff`) and a 0–1 range assumption are **not confirmed** by anything I fetched. Treat them as hypotheses to check by saving a preset from Diva and reading it.
- Common Diva parameter names: I did not find a sourced list. Use the printed labels in the manual (CUTOFF, RESONANCE, PW, etc.) as a starting point for mapping, and confirm the file keys empirically.

Practical method (for anyone doing this): save two presets that differ by one knob, diff the files, and map keys to UI labels. This is how most community mappings are built.

## 3. Generic VST2 FXP / FXB layout

Source for FXP header: https://fxp.readthedocs.io/en/latest/api/ (fetched, Python `_fxp` struct). FXB and magic values from the VST2 SDK are background knowledge and marked where used.

Big-endian throughout (verified from the struct):

| Offset | Field | Size | Notes |
|---|---|---|---|
| 0 | chunkMagic | 4 | `CcnK` (verified) |
| 4 | byteSize | 4 | Size of data after this field. Background: in the VST2 SDK it excludes the first 8 bytes. **[unverified, background]** |
| 8 | fxMagic | 4 | Preset type: regular = `FxCk`, opaque chunk = `FPCh` **[byte values unverified, background]**. The fetched page names `REGULAR` and `OPAQUE` but not byte values. |
| 12 | version | 4 | Constant `1` (verified) |
| 16 | fxID | 4 | Plugin ID, ASCII (verified) |
| 20 | fxVersion | 4 | Plugin version (verified) |
| 24 | numParams | 4 | **FXP uses numParams, not numPrograms.** numPrograms is an FXB (bank) field. (Correction to the brief.) |
| 28 | prgName | 28 | ASCII, padded (verified) |
| 56 | body | — | Regular: `numParams` big-endian float32 values (verified). Opaque: uint32 BE `size` then `size` bytes of plugin-specific data (verified). |

FXB (bank) files use the same `CcnK` header with a bank magic and `numPrograms` in place of `numParams`, followed by programs. **[FXB magic `FBCh`, background, unverified here]**. The fetched page says its parser should not be used for `.fxb`.

Reverse-readable vs opaque:

- Readable by anyone: the header and, for regular FXP, the float parameter array, which is the plugin's normalized 0–1 parameter values in index order.
- Opaque: the mapping from index to meaning. Parameter index N has to be learned per plugin, and for opaque chunks (`FPCh`) the content is entirely plugin-specific. Serum 1 and Diva both have to be mapped by experiment.
- Serum 2 `.SerumPreset` is not an FXP at all (see 1a).

## 4. Legal notes

These are general observations, not legal advice.

- Reading preset files to build interoperability tools is common, but the end-user license agreements for Serum and Diva may restrict reverse engineering. Check the EULA for each product before distributing a tool.
- Do not redistribute factory or third-party preset banks, sound content, or wavetables extracted from the products. The packager tools above are for the user's own presets.
- Trademarks: "Serum," "Xfer," "Diva," and "u-he" are third-party marks. Use them descriptively only.
- Licenses of the open-source tools mentioned were not confirmed (the packager README did not state one in the fetched text). Check each repo's LICENSE before copying code.

## Summary

- Serum 2 `.SerumPreset`: well documented by community tooling. Header is `XferJson` + JSON; payload is zstd + CBOR. Field meanings are largely opaque.
- Serum 1 `.fxp`: VST2 container, but payload meaning only partly reverse-engineered.
- Diva `.h2p`: text-based per the user's brief, but this is **not** confirmed by sources. Key names are unverified.
- VST2 FXP header: verified from the fetched struct, with the numParams correction above.
