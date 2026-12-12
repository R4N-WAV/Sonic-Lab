---
title: Atelier — Baseline engineering brief
subtitle: R4N · developer workbench: block graph ("Bridge"), audition, measurement, Blueprint export · repo Sonic-Lab · audited commit 7fd3cbb (claude/clever-knuth-7syfzn) · source version 1.0.0 · PDF r1 · 2026-12-11
status: PARTIAL — no DAW capture, harness fonts differ from shipped build, no Windows run
footer: Atelier_Baseline_1.0.0_7fd3cbb · R4N plugin baseline audit
---

## Producer summary (one page)

**What it is.** Atelier (repo `Sonic-Lab`) is a private Windows VST3 *workbench*, not a consumer effect. You build a processing tree from 18 block types on a node graph called the Bridge, between Input and Output. The source can be the DAW input, a built-in signal generator or a file. You A/B the result against the loudness-matched dry signal, measure it (spectrum, THD, transfer function, compressor curves), and export a **Blueprint**: a JSON/PDF/WAV package meant to be turned into a stand-alone plug-in.

**Verified on this build (Linux, same source):**
- All project test suites pass: 37 core DSP checks, 69 block checks and 74 plugin checks.
- pluginval strictness 5 passes.
- My own reference test of the graph executor passes 7/7:
  - Serial Gain +6 dB equals `x·10^(6/20)` within 3×10⁻⁸.
  - +6 then −6 dB returns the input.
  - Two parallel unity paths sum to exactly 2×.
  - An oversampled Saturation block (64 samples latency) in parallel with a dry path arrives sample-aligned: a single impulse peak of 2.0 at 1000 + 64.
  - Processing order is respected: Gain → Saturation differs from Saturation → Gain by 10.8 dB of peak level.

**Main findings.**

| Area | Finding | Severity | Recommendation |
|---|---|---|---|
| Graph executor | Correct DAG with latency-aligned summing and lock-free plan swap. Each edit compiles a new plan with **fresh (zeroed) alignment delay lines**. Inference, not tested: an edit during playback can cause a short discontinuity on delayed paths. | Low | Keep; test edits during playback in FL. |
| Latency | Total latency changes when a latent block is enabled or disabled (64 → 0 measured). It is reported via `setLatencySamples` **from the audio thread**, one block late. | Medium (DAW sync for a dev tool) | Accept for a dev tool, or report the worst-case fixed latency. |
| Automation | Block parameters are **not host-automatable**. Only Source, A/B, gain match, trims and generator are. | Info (documented) | Keep, by intent. |
| Identity | Source said **0.4.0** until 2026-12-06. It was renumbered to 1.0.0 for release (10bf691). The manufacturer code is **`R4Nn`**, unlike the `R4Nx` used by Anbu, Neethi, Isai, Kural and Thudi. | Low | Record it; never change it in a rename. |
| UI | "Maison" paper/ink theme; full-width Bridge; block editors in the centre. Captured in the harness **with system fonts** (the OFL fonts are fetched only by CI). | Info | Capture in FL with the shipped build. |

<div class="pagebreak"></div>

## 1. Identity and version ledger

| Item | Value | Source |
|---|---|---|
| Public name | Atelier ("ATELIER by R4N") — sound design, measurement and DSP development workbench | `README.md`, manifest |
| Internal names | Repo **Sonic-Lab**; CMake project `Atelier`; core library `sonic_core` (namespace `sonic`); launcher ID `r4n.atelier` | `CMakeLists.txt`, manifest |
| Repo / branch / commit | R4N-WAV/Sonic-Lab · `claude/clever-knuth-7syfzn` · **7fd3cbb** (2026-12-06) | git |
| Dirty | Clean (`git archive`) | – |
| Release commit | v1.0.0 manifest `sourceCommit` = 7fd3cbb (built from this commit) | manifest |
| Format / OS | VST3, Windows x64 only (per ARCHITECTURE) | `ARCHITECTURE.md` |
| Tested here | Linux x86_64, GCC, JUCE 8.0.9, LTO off; pluginval 1.0.4; atelier_snapshot harness. **No DAW.** | this audit |
| Source-declared version | 1.0.0 (was 0.4.0 at ec77714) | `CMakeLists.txt:2`; `git diff ec77714 7fd3cbb` |
| Built here / published | 1.0.0 / 1.0.0 (Windows moduleinfo; CID `ABCDEF019182FAEB52344E6E41746C72`) | local build; release zip |
| Installed in FL Studio | **Unknown**. TODO.md lists "DAW test by R4N (FL Studio 25)" as **open**. | `TODO.md` |
| Engine / UI revision | Product revisions v0.1–v0.4 in commit titles. UI "Maison" look since v0.3 (20ed393). Design number **untracked**. | git |
| Baseline screenshot ID | ATELIER-B1-* (audit reference) | – |
| PDF revision | r1 | – |

**Discrepancy.** `TODO.md` still says "v0.4 (current)", while the binary says 1.0.0. The 1.0.0 number is a release-tooling renumbering, not a feature milestone.

## 2. What the musician (developer) does

**Purpose and I/O.**
- Main stereo (or mono) input and output, plus an optional stereo sidechain, enabled by default.
- Source: DAW input, generator (sine, sweeps, noise …) or a file.

**Example session.**
1. Insert Atelier on an FL mixer track.
2. Click *Templates* and choose a mixing chain, or click block buttons (Tube, EQ, Comp …) to add blocks.
3. Wire them in series or in parallel on the Bridge.
4. Play audio, toggle A/B. B is the dry signal, delayed by the Bridge latency and loudness-matched.
5. Read the Spectrum and Readout panels.
6. Click *Export blueprint*. It writes `Documents/Atelier_Export/<Name>[_revNN]/` with JSON, PDF, plots, CSV and WAV renders.

**Global host parameters (APVTS root `ATELIER`).**
- `src.mode` (Source: DAW / Generator / File)
- `chain.bypass` (A/B, B = dry)
- `ab.gain_match` (on)
- input/output trims
- `gen.run`, `gen.waveform`, `gen.channels` and the other generator settings
- the file gain

Block parameters live in core atomics and are saved inside the `BRIDGE` tree. They are **not** exposed to host automation.

**Blocks (18 types, `core/src/ModuleRegistry.cpp`).**
- Character: Tube, Tape, Transformer ("Iron"), Console, Saturation (7 recipes + H2–H10 designer)
- Dynamics: Compressor (Opto, FET, VCA, Vari-Mu, Diode-bridge), Transient
- Tone: Parametric EQ (24 bands, dynamic, M/S, linear phase, EQ Match), Filter, Exciter
- Space: Delay, Reverb (FDN)
- Modulation: Chorus, Flanger, Phaser
- Pitch: rotating-tap shifter
- Utility: Stereo, Gain

There are 84 block presets and 36 templates. **Exercised here:** Gain, Saturation and graph routing (my reference test). All 18 blocks run through the project's 69 module checks.

## 3. What it was built on

| Layer | What | Evidence |
|---|---|---|
| Language | C++17 | – |
| Framework | JUCE **8.0.9** (AGPLv3 / commercial). VST3 SDK via JUCE. | `plugin/CMakeLists.txt:6-8`; ARCHITECTURE |
| DSP core | `sonic_core`, JUCE-free static library; all 18 blocks, Graph, oversampler (linear-phase polyphase FIR, fixed 64-sample latency), convolver, analysis | `core/` |
| Tests | `sonic_core_tests`, `atelier_module_tests`, `atelier_plugin_tests`; snapshot harness `atelier_snapshot` | `CMakeLists.txt`, `plugin/CMakeLists.txt` |
| UI | JUCE vector drawing. OFL fonts are downloaded by CI from Google Fonts at build time; they are not in the repo. | `build.yml:30-36` |
| Installer | Inno Setup | `installer/atelier.iss` |

```
cmake -S src/Sonic-Lab -B build/Sonic-Lab -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DFETCHCONTENT_SOURCE_DIR_JUCE=deps/JUCE-8.0.9 -DATELIER_LTO=OFF            # ok (70/70)
sonic_core_tests       # 37 checks, 0 failed
atelier_module_tests   # 69 checks, 0 failed
atelier_plugin_tests   # 74 checks, 0 failed (xvfb)
atelier_snapshot <dir> # 15 PNGs
pluginval --strictness-level 5 --validate-in-process --skip-gui-tests Atelier.vst3   # SUCCESS
g++ tools/atelier_graph_ref.cpp libsonic_core.a  # audit reference test, 7/7 ok
```

## 4. Graph executor and audio path

```dot
digraph G { rankdir=TB; nodesep=0.35; ranksep=0.32; node [shape=box, style="rounded,filled", fillcolor="#f3efe6", fontname="DejaVu Sans", fontsize=11]; edge [fontname="DejaVu Sans", fontsize=9];
ed [label="MESSAGE THREAD — Bridge edit: addNode / connect / disconnect (cycle check)"];
st [label="BRIDGE ValueTree (BLOCK id,type,name,x,y,mix,out_db,enabled,PARAMS + WIRE from,to); undo/redo snapshots"];
ord [label="activeOrder(): nodes on an Input→Output path, Kahn topological sort"];
comp [label="commit(): new compiled plan — per-node buffers, predecessor lists, fresh alignment delays"];
swap [label="atomic swap current ← plan (old plans → graveyard, freed on message thread)", fillcolor="#fff"];
src [label="AUDIO THREAD — source: DAW input | generator | file → input trim", fillcolor="#e8eef3"];
sum [label="for each node in order: sum predecessors, each delayed by (arrival − its latency)", fillcolor="#e8eef3"];
mod [label="module->process() if enabled (latency L); dry delayed by L; mix + out gain ramps; NaN guard", fillcolor="#e8eef3"];
out [label="Output node: aligned sum → total latency = max arrival", fillcolor="#e8eef3"];
ab [label="A/B: B = input delayed by latency, loudness-matched → output trim → DAW", fillcolor="#e8eef3"];
lat [label="setLatencySamples() when changed (audio thread)", fillcolor="#f7dcdc"];
fifo [label="ScopeFifo → AnalysisWorker thread: spectra, THD, H1 transfer, PHAT delay → UI"];
ed -> st; ed -> ord -> comp -> swap; swap -> sum [label=" picked up per block"]; src -> sum -> mod; mod -> sum [label=" next node", style=dotted]; mod -> out -> ab -> lat; out -> fifo [style=dashed];
}
```
<p class="foot">Figure 1 — Graph executor and audio path, traced from <code>core/src/Graph.cpp</code> (<code>activeOrder</code> L208-255, <code>commit</code> L259-318, <code>process</code> L347-375, <code>processChunk</code> L377-451) and <code>plugin/Source/PluginProcessor.cpp</code> (<code>processBlock</code> L293-344, <code>graphToTree</code> L112-150).</p>

| Stage | Role | File / symbol | Implementation | Provenance | Confidence and evidence |
|---|---|---|---|---|---|
| Node creation | factory by type ID | `ModuleRegistry.cpp` `createModule`; `Graph::addNode` L78-100 | `std::make_unique<T>`, prepared at the graph rate | Custom | High |
| Routing / cycle safety | DAG only | `connect` L134-147, `wouldCreateCycle` L115-132 | reachability test | Custom | High |
| Processing order | topological | `activeOrder` L208-255 | Kahn's algorithm over nodes on an Input→Output path. Unconnected blocks are not run. | Standard algorithm | High; verified by order test |
| Latency alignment | join without phase errors | `processChunk` L390-400, L439-449 | Per-edge stereo delay lines; delay = arrival − source latency | Custom | High; verified by impulse test |
| Bypass (per block) | `enabled` | L403-405 | Disabled = pass the summed input; latency contribution 0 | Custom | High; verified (64 → 0) |
| Mix / output gain | per block | L414-428 | Linear ramp per block; dry delayed by block latency | Custom | High |
| Plan swap | real-time safety | `commit`, `process` L347-375 | atomic `current`/`inUse` with graveyard | Custom | High (code); thread-safety not stress-tested here |
| Serialization | session recall | `graphToTree`/`treeToGraph`; `getStateInformation` L548-556 | `BRIDGE` (format 1) inside the APVTS XML | Framework primitive + custom schema | High; plugin test "3 blocks, 5 wires restored" |
| Blocks (18) | the sound | `core/src/modules/*` | Project implementations of standard methods: RBJ biquads, FDN reverb, rotating-tap pitch, polynomial/recipe saturation, 5 compressor detector/law models, partitioned convolution | Custom compositions | Medium: not each block traced line by line |
| Oversampler | anti-alias for the nonlinear blocks | `core/src/Oversampler.cpp` | linear-phase polyphase FIR, 1/2/4/8×, constant 64-sample latency | Custom (standard method) | High (latency verified = 64) |
| Analysis | measurement | `Analysis.cpp`, `TransferAnalyzer.cpp`, `AnalysisWorker` | FFT, Welch H1, coherence, PHAT | Standard methods, project code | Medium |

**Comparison with a known reference.** See the producer summary and `out/Atelier/graph_ref.log`. A simple chain reproduces the analytic result to float precision, and the parallel join is sample-aligned.

## 5. Actual UI

<figure><img src="../out/Atelier/shots/main.png"><figcaption>Figure 2 — Main view: Spectrum, Readout, Bridge with Generator → Tube → EQ → Compressor → To DAW, a parallel Delay and an unconnected Pitch block. Capture: <b>atelier_snapshot</b> (project harness, <code>tests/Snapshot.cpp</code>), Linux build of 7fd3cbb, JUCE 8.0.9, xvfb, 1600×1000. <b>System fallback fonts</b>: the CI-fetched OFL fonts are absent, so lettering differs from the shipped Windows build. No audio was fed, so the readouts show −inf. Audit ID ATELIER-B1-main.</figcaption></figure>

<figure><img src="../out/Atelier/shots/eq.png" style="max-width:49%"> <img src="../out/Atelier/shots/comp.png" style="max-width:49%"><figcaption>Figure 3 — Block editors opened in the centre: Parametric EQ and Compressor (same harness and build). Editors for saturation, tape, reverb, phaser, transient, pitch, stereo, filter, delay, input and export are in <code>out/Atelier/shots/</code>.</figcaption></figure>

**Missing views (capture steps).** In FL Studio 25 on Windows with the installed 1.0.0: the main view at 100 %, the Templates menu, the sidechain Input view with FL routing, and the Export dialog plus the resulting Blueprint folder.

## 6. Engineering status

| Topic | Status | Evidence |
|---|---|---|
| State | APVTS XML root `ATELIER`, plus `BRIDGE` (format 1) with `BLOCK`/`PARAMS`/`WIRE` children. Block param IDs come from each module's `ParamSpec`. | `PluginProcessor.cpp:112-160, 548-575` |
| Identity | **Manufacturer `R4Nn`**, plugin `Atlr`, bundle `com.r4n.atelier`, CID `ABCDEF019182FAEB52344E6E41746C72`, categories Fx/Analyzer | `plugin/CMakeLists.txt:16-18`; moduleinfo |
| Files | Block presets `…/Atelier/Block presets/<type>/`; templates; exports `Documents/Atelier_Export/` | `BlockPresets.cpp:166`, `Blueprint.cpp:456` |
| Layouts | main mono/stereo (in = out), sidechain mono/stereo; 5.1 rejected | plugin tests |
| Latency | Dynamic: the sum along the longest active path (64 per oversampled block). Reported from `processBlock` after processing. | `processBlock` L337-343; ref test |
| Real-time | No allocation on the audio thread (design rule; plan swap). The `setLatencySamples` call from the audio thread is a host-compatibility risk. | code |
| Known limitations (project's own) | Filter blocks shift phase in parallel sums; dynamic EQ is static in linear phase; modulation blocks are not render-deterministic; DAW routing not yet confirmed in a DAW | `TODO.md` |
| Tests | 37 + 69 + 74 project checks plus 7 audit reference checks, all pass; pluginval ok | `out/Atelier/*.log` |

**Rename must preserve.**
- Codes `R4Nn`/`Atlr`.
- APVTS root `ATELIER` and the `BRIDGE` schema with all block type IDs (`character.tape`, …) and `ParamSpec` IDs. Renaming a block type ID breaks saved bridges, templates and presets.
- Launcher ID `r4n.atelier`, Inno key `{6E2C1B8A-4F7D-4C1E-9A3B-52A7F0D1A4E1}_is1`, and the `Atelier_Export` folder used by downstream tools.

## 7. Decision page

| Track | Finding | Severity | Next action |
|---|---|---|---|
| **Naming** | The repo name (Sonic-Lab) differs from the product name (Atelier). The version jumped 0.4 → 1.0 for release only. The manufacturer code differs from the family. | Low | Rename freely at display level. Keep `R4Nn` permanently. Align the README/TODO version text. |
| **UI** | Complete, distinctive dev UI; the shipped fonts were not captured. | Info | Keep; capture in FL. |
| **Engine (graph executor)** | Verified correct for serial, parallel, latency alignment and order. Risks: latency changes during playback; delay-line reset on edit (inferred). | Low–Medium | **Keep.** Optional *tune*: report a fixed maximum latency, or ramp across plan swaps. |
| **Engine (blocks)** | 18 custom blocks, tested by the project's measurement tests. Their sound quality was not judged here. | Info | **Insufficient evidence** for any per-block rebuild; needs listening per block. |

**FL Studio listening/usability test (≈15 min).**
1. Load the "Warm glue" template (or Tube → EQ → Comp) on a drum loop and A/B. Is B level-matched?
2. Add a parallel Delay while playing: is there an audible click or dropout at the moment of the edit?
3. Toggle a Saturation block on and off while playing: does the track jump in time (latency change)?
4. Save the project, reopen it, and check that the Bridge and all block settings come back.
5. Export a Blueprint and open its PDF.

**Pending owner decisions.**
1. Is a variable reported latency acceptable, or should it be fixed?
2. Should block parameters become automatable?
3. Is Atelier a public product, or does it stay internal (this decides the naming effort)?
4. JUCE licence route if Atelier is ever distributed.

## 8. Evidence index

| Claim | Evidence (7fd3cbb) | Kind |
|---|---|---|
| Graph is a DAG with topological order and aligned joins | `core/src/Graph.cpp` L115-255, L377-451 | Verified (code) |
| Serial/parallel/latency/order correct | `work/out/Atelier/graph_ref.log`; `work/tools/atelier_graph_ref.cpp` | Verified (this build) |
| Project tests pass | `work/out/Atelier/{sonic_core_tests,atelier_module_tests,plugin_tests}.log` | Verified |
| pluginval | `work/out/Atelier/pluginval.log` | Verified (Linux) |
| Version renumbered 0.4.0 → 1.0.0 | `git diff ec77714 7fd3cbb -- CMakeLists.txt`; commit 10bf691 | Verified |
| Manufacturer `R4Nn` | `plugin/CMakeLists.txt:17`; moduleinfo CID | Verified |
| Block params not automatable | `ARCHITECTURE.md`, `TODO.md`; APVTS layout | Verified |
| UI images | `work/out/Atelier/shots/*.png` (harness, system fonts) | Verified, with caveat |
| Edit-time discontinuity | `commit()` allocates fresh delay lines | Inference — not measured |
| FL Studio behaviour | TODO.md: DAW test open | Unknown |
