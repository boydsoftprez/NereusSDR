# Receiver DSP and filter setup

The desktop DSP menu and VFO DSP tab provide quick controls for the selected slice. Detailed controls are in **File > Settings > DSP**. These settings act on receiver or transmitter DSP at the Core. A phone presents quick receiver controls in **Modes** and its **RX** sheet, while Core-described Setup controls are available only when that Core advertises them. A control may be omitted or disabled because the radio, Core build, neural asset, or current operating state does not support it.

For routine listening, start with the active slice's mode, filter and AGC controls. Change one DSP method at a time, compare the same signal, and check both intelligibility and the noise between transmissions. Noise processing can suppress wanted speech or create artifacts. Turn a method off if its result is worse. The detailed controls below are tuning tools, not a requirement to enable every processor.

## Choose and tune receiver AGC

Open the selected VFO's **DSP** tab or **Setup > DSP > AGC/ALC**. You can also right-click **AUTO** in the RX applet, or an **AGC-T** slider, to open that page. Confirm that you are editing **RX1 AGC** for the intended receiver. **Mode** offers Off, Long, Slow, Med, Fast and Custom. Begin with a preset mode; Custom exposes the individual response controls.

- **Attack** sets how quickly gain responds when signal level rises.
- **Decay** sets the gain recovery time after a strong signal. Longer values hold down gain longer after a peak.
- **Hang** holds the gain state after a strong signal. **Hang Threshold** sets the level at which the hang behavior engages.
- **Slope** controls gain difference for weak and strong signals.
- **Max Gain** caps AGC gain even on weak signals. **Fixed Gain** is the receiver gain used when AGC is Off.
- **Auto AGC RX1** adjusts AGC from the measured noise floor. **± Offset** shifts its target from that floor in dB. It holds its last receive measurement and leaves the threshold alone while the station is on the air; see [Set receive volume and AGC deliberately](03-receive.md#set-receive-volume-and-agc-deliberately).

To reduce pumping from a nearby strong signal, compare a slower mode or longer decay and lower the maximum gain. To make weak signals rise sooner after a peak, reduce decay or hang in Custom. Read the controls back and compare on the same audio. Do not use receiver AGC settings to correct an antenna, preamp or overload problem. The page also contains the **RX Leveler** (below), and **TX Leveler** and **TX ALC** controls, which are transmit processing; the RX selector does not make them receiver settings. See [chapter 14](14-voice-profiles.md) for TX processing.

## Even out station loudness with RXL

The receive leveler (RXL) rides each voice on a net toward one listening level. It lifts a quiet station and can turn a loud one down, so the AF slider stays your volume. It lifts only while a station shows above the noise, and never near ADC overload, and it starts letting go about a second after the voice stops. With the panadapter running, a neighbor poking into the filter's edge away from the carrier is left out of the reading; a neighbor strong enough to move the AGC still moves the level. It adds no delay.

Turn it on with **RXL** on the selected flag's **DSP** tab. Right-click **RXL** for the mode, **Listening target** and **Maximum boost**, and **More Settings...** for the full **RX Leveler** section of **File > Settings... > DSP > AGC/ALC**:

- **Off** leaves the audio exactly as it is. **Auto** uses the speech preset. **Custom** uses the settings below.
- **Listening target**: the speech level every voice is moved toward, measured before the AF slider. -24 to -6 dB; Auto uses -12.
- **Maximum boost**: the most RXL may lift a quiet voice. 0 to 30 dB; Auto uses 20.
- **Maximum cut**: the most RXL may turn a loud voice down. 0 never turns a voice down. 0 to 12 dB; Auto uses 6.
- **Attack**: how quickly the gain rises when a voice is quiet. 300 to 5000 ms; Auto uses 1000.
- **Release**: how quickly the gain lets go when a voice is louder, or after a pause. 200 to 3000 ms; Auto uses 600.
- **Gain now** shows what RXL is doing to this receiver: a plus figure is a lift, a minus figure a cut. It reads **Gain now: off** with RXL off, and gives the reason in a mode RXL leaves alone.

While RXL is on, the flag shows the same figure, such as **RXL +12 dB**. Hover over it for what it is doing.

RXL starts off, and each receiver keeps its own setting. It levels LSB, USB, DSB, AM and SAM and leaves the other modes as they are, so decoders hear the band unchanged. VAX and TCI always get the plain audio in every mode. RXL is separate from the **TX Leveler** on the same page. On the phone and iPad it is in the **Modes** tab.

## Select a noise reduction method

Use the selected slice's VFO **NR** control or **DSP > NR** to choose one receiver noise-reduction method. **DSP > NR** lists **NR1** to **NR4**, **DFNR**, the four NNR choices (**NNR Voice Standard**, **NNR Voice Premium**, **NNR CW Standard** and **NNR CW Premium**) and **MNR**. It follows the active slice, and a choice you cannot use is grayed out with the reason. Start with the same wanted signal, filter, AGC and audio level for every comparison. Change only the NR choice, listen with it off and on, and keep the method only if the wanted speech or tone is clearer. A neural or platform-specific option can be unavailable while ordinary methods remain available; use its displayed readiness reason.

Choose a control that matches the symptom before changing an NR method:

| What you hear | First comparison | Readback and next step |
| --- | --- | --- |
| Clicks, pulses or other separate impulses | Compare **NB** and **NB2**; if needed, compare **SNB** separately. These blankers are separate from the NR selector. | Keep the wanted peaks intact. Use [chapter 3](03-receive.md#select-noise-treatment-by-the-problem) for the quick controls and blanker entry points. |
| One steady background wash | Compare one available NR method at a time, with the same speech and the same passband. | Check intelligibility and noise between words. If consonants disappear or processing artifacts become distracting, turn off the last method or restore its prior value. |
| One persistent carrier or tone | Compare **ANF** or a narrow manual **TNF** notch. | Confirm that nearby wanted audio remains. These tone controls are not NR methods; see [Add and adjust tunable notches](#add-and-adjust-tunable-notches). |
| A nearby station overlaps the passband | Narrow the affected filter edge before adding more noise processing. | Verify the wanted signal remains inside the passband, then repeat the listening comparison. See [chapter 3](03-receive.md#choose-and-adjust-the-receive-passband). |
| Speech becomes watery, clipped or unstable after processing | Bypass the most recently changed method or restore the recorded value. | Compare again against the unchanged baseline. Do not add another processor until the first change has been accepted or reversed. |

For a method comparison, use this sequence:

1. Select the receiver you control. Read back its mode, passband and AGC before changing DSP; keep those conditions fixed during the comparison.
2. Listen with NR off and note the wanted speech/tone and the noise between words. Select one candidate method from the NR control and check that its button/readback shows it active.
3. Compare the same signal with the method enabled. If a different method is offered, turn off the first before selecting the next; do not stack alternatives.
4. Keep the method only when intelligibility improves without unacceptable artifacts. If it is worse, turn it off or restore its previous tuning value, then confirm the NR readback.
5. If the option is disabled or shows a warning, follow the Core/build reason under [Neural receiver methods and model assets](#neural-receiver-methods-and-model-assets). A changed number or enabled indicator alone does not establish better reception.

The detailed entry point is **Setup > DSP > NR/ANF**. These controls apply to the selected receiver as you change them; they are not a staged profile editor. The number beside each slider also follows a change you make somewhere else, such as the slice flag. Use the row for the active method only:

| Method | Available tuning and scope | Use the readback to |
| --- | --- | --- |
| **NR1** | The VFO popup has **Taps**, **Delay**, **Gain**, **Leak** and **Position** (**Pre-AGC** / **Post-AGC**). The numeric units for the first four are not defined by this interface. | Make one small change and compare the same signal. Do not infer a control meaning from its name. |
| **NR2** | The popup has **Gain Method** (Linear, Log, Gamma, Trained), **NPE Method** (OSMS, MMSE, NSTAT), **AE Filter**, and **Noise post proc**. Setup provides **T1** (-5.0 to +5.0, default -0.5), **T2** (0.0 to 2.0, default 0.20), **Position**, and post-processing **Enable**, **Level**, **Factor**, **Rate** and **Taper**. The interface describes T1 as noise-estimator asymmetry; it calls T2 a training parameter without a further operator definition. | Compare AE Filter on/off on the same audio. Change one cascade value at a time and reverse it if speech artifacts worsen. |
| **NR3** | RNNoise with **Position** and **Use fixed gain for input samples**. The Core-wide model selector and **Models…** dialog are described under [Choose the NR3 model](#choose-the-nr3-model). | Read **Status** after a model request. Keep the last available method if the Core refuses the change. |
| **NR4** | **Reduction** (0-20 dB), **Smoothing** (0-100), **Whitening** (0-100), **Rescale** (0-12), **SNRthresh** (-10 to +10 dB), and **Algorithm** (Algo 1/2/3). | Compare one field at a time. The interface does not describe the audible distinction between the three algorithms. |
| **DFNR** | **Attenuation Limit** (0-100 dB) and **Post-Filter Beta**. The quick popup reaches 1.00; Setup limits Beta to 0.30. The Core/build status explains whether it can run. | Read the actual value at the entry point you use. Do not assume an unavailable control is enabled by its parent NR selection. |
| **MNR** | macOS MMSE-Wiener noise reduction. **Strength**, **Aggressiveness**, **Floor**, **Alpha**, **Bias**, **Gsmooth** and **Reset** are available in the popup and Setup. | Read the platform/readiness state, begin with **Reset** if you need a known comparison, and reverse any change that degrades speech. |

The VFO popup and Setup page can present different entry points or ranges. Read the value at the control you changed. Do not reuse a numeric interpretation or range from another method.

For the neural methods, compare against the same short speech passage and note the starting values. **DFNR** offers **Attenuation Limit** from 0 to 100 dB; its Setup **Post-Filter Beta** range is 0.00 to 0.30 while the quick popup reaches 1.00. Reduce attenuation if wanted peaks disappear. If the Core/build disables DFNR, follow its displayed reason. **MNR** has a **Reset** action and reports when the Core platform cannot run it. Neither status nor a saved value proves that the audio improved.

## Neural receiver methods and model assets

DFNR, NR3 and NNR use neural processing; MNR is a separate macOS MMSE-Wiener method. Their readiness paths differ. DFNR depends on build/runtime support and Core resources, MNR on the Core platform, and NNR on the model files the Core can load. A phone requests Core-side processing; it does not run these receiver methods locally.

### Choose the NR3 model

1. Open **File > Settings... > DSP > NR/ANF > NR3**. The **RNNoise Model (Global)** group holds the model selector. The model belongs to the Core and applies to every receiver, in local and remote windows alike.
2. Choose a model from the selector. The Core offers its bundled large and small models and any you have added.
3. To add, save or review the Core's NR3 models, choose **Models…** to open **NR3 Models**.
4. Read the status line under the selector. If it says the model list could not be loaded right now, wait for the Core and reopen the page before changing anything.

### Choose Voice or CW noise reduction

NNR has four model choices: **Voice Standard**, **Voice Premium**, **CW Standard** and **CW Premium**. The Voice choices are for speech and the CW choices are for Morse. Premium uses more processing on the computer that runs the receiver.

Each receiver remembers two choices: one for CWU and CWL, and one for all other modes. Changing between CW and another mode brings back the choice you made there. **Voice Standard** is the default, and a choice you had already made carries over. Pick a choice from **DSP > NR**, from **Model** in the VFO **NNR** popup or on **Setup > DSP > NR/ANF > NNR**, or with the phone's **NNR model** buttons. A window or phone connected to an older Core cannot use a model that Core does not have.

### Select or repair an NNR model

The CW models are built in. The files you can replace are the two Voice
ones, shown as **Standard model** and **Premium model**.

1. Open **Setup > DSP > NR/ANF > NNR** and choose **Models…**. Read the
   **Standard model** and **Premium model** selections, **Active** labels and
   **Status** before replacing a choice. NNR tuning is per slice; these model
   assignments and their files belong to the Core.
2. If a selected model is missing or incompatible, choose a bundled model or
   a valid compatible Core asset from the appropriate selector. A saved name
   is not proof that the Core can run the file.
3. To inspect or transfer an asset, choose **Models…** to open **NNR Model
   Files**. The table shows Label, Format, Encoding, Size, Identity and
   Compatibility. Select the row and expand **Details** for validation errors.
   **Refresh files** reloads the Core list; **Import...** transfers a local
   asset to the Core; **Export...** saves the selected Core asset locally.
   These actions do not download models from a network catalog.
4. Select the intended compatible model, then inspect the pending/active
   readbacks. The pending choice takes effect through **Apply models and
   reconnect**. Do this off air: it reconnects the radio and the Core refuses
   it while transmitting.
5. After reconnecting, recheck the **Active** labels and **Status**, select the
   intended slice and repeat the audible comparison. If readiness still
   fails, retain an available receiver method while resolving the reported
   compatibility or runtime reason.
6. If you connect to a different Core during a transfer, reopen the asset
   dialog and load that Core’s files before another request. NR3, DFNR and
   MNR have separate model/readiness paths; this NNR procedure does not
   repair their assets.


The VFO **NNR** popup offers **Model** (the four choices above) and **Suppression** (-50 to -10 dB, default -25 dB). More-negative values permit stronger suppression. **Advanced** exposes **Position**, **Alpha**, **Alpha knee**, **Noise time**, **Maximum gain**, **Attack** and **Release**. **Reset tuning** restores these tuning values without changing the model assignment. The **Diagnostics** group is temporary until reconnect: **Runtime**, **Models**, **Rate / latency**, **Source** and **Status** report Core processing state. **Test Mode** offers **Network**, **Identity** or **Low-pass**; **Output Mode** offers **Duplicate I/Q** or **Q zero**. **Apply until reconnect** applies these diagnostic modes to the current session. Restore **Network** and **Q zero** before resuming normal reception; reconnect also resets the diagnostic choices. These diagnostics are status checks, not routine audio adjustments.

| NNR control | Range and default | Meaning shown by the controls |
| --- | --- | --- |
| **Suppression** | -50 to -10 dB; -25 dB | More-negative values permit stronger suppression. |
| **Position** | **Pre-AGC** or **Post-AGC** | Places NNR before or after automatic gain control. |
| **Alpha** / **Alpha knee** | 0-4 (1); 0-40 dB (10 dB) | Alpha reshapes gains below the knee. 1 leaves them unchanged; higher values deepen them and lower values lift them. |
| **Noise time** | 0.05-30 s; 2 s | Time constant for normalizing input power before the neural network. |
| **Maximum gain** | 0-24 dB; 12 dB | Limits gain the neural stage may add. |
| **Attack** / **Release** | 0-500 ms each; 0 ms | Set how quickly suppression engages and relaxes. Zero uses the model response. |

For ordinary NNR tuning, **Position** chooses processing before or after AGC. **Alpha** reshapes gains below **Alpha knee**: 1 leaves them unchanged, above 1 deepens them, and below 1 lifts them. **Noise time** sets the input-power normalization time constant; **Maximum gain** limits added gain. **Attack** and **Release** set suppression transitions, with zero using the model response. For a repeatable comparison:

1. Select the intended slice and listen to steady speech with NNR off. Note consonant clarity and background noise, then select a ready model and enable NNR.
2. Confirm the active model/runtime readback. Start with **Reset tuning** if you need a known baseline, then adjust **Suppression** and compare the same speech with NNR enabled and bypassed.
3. Change one advanced value at a time and note its prior value. Compare **Alpha** with **Alpha knee** as a pair; compare **Attack** and **Release** during speech transitions. Keep diagnostic Test/Output modes at **Network** and **Q zero**.
4. If consonants, level stability or transitions worsen, restore the recorded value or choose **Reset tuning**, then repeat the comparison. The status indicator confirms processor state, not audio quality.

A current Core keeps your selected NNR model running when receiver processing falls behind. An amber warning reports measured queued or skipped receiver input; high CPU activity alone does not trigger it. In the NNR popup or Settings, and on the phone in **Modes > Noise** or the **RX** panel, choose **Use Standard**, which switches that receiver to **Voice Standard**, or **Turn NNR off**. Turning NNR off retains your model preference. Leaving the warning alone keeps NNR running. The warning clears after measured recovery; an empty warning is not a guarantee of healthy audio. Compare the sound after any change.

An older Core may still reduce Premium to Standard or turn NNR off automatically. Its actual limit remains visible separately, with **Try again** when that Core supports retry. Retry requests the saved model again; the older Core may reduce it again under continuing load. Model availability and runtime errors remain separate from a processing warning. Phone **NNR model** buttons select one of the Core's choices; **Reset** resets the tuning controls for this receiver. Readiness does not prove improved audio.

## Run an audio plugin on receive (FX)

FX runs an audio effect plugin on one slice's receive audio, after noise
reduction. The speaker, VAX, TCI and recordings all hear the result. Each slice
has its own FX, and it is off and empty until you choose a plugin.

Plugins are installed on the computer running the Core, and they have to be
made for that computer and its processor. NereusSDR looks in the standard plugin
folders, and in one folder of your own that you choose in **File > Settings... >
DSP > NR/ANF > Plugins**, where **Rescan** looks again and lists what was found
and what could not be read. Nothing is looked for when NereusSDR starts, unless
a plugin you chose is missing from the list.

1. On the slice's VFO flag, click **FX**. With no plugin chosen, this opens the
   list.
2. Choose a plugin. **Search by name or maker** narrows the list.
3. Click **FX** to turn it on and off.
4. Right-click **FX** for the panel: **Change...**, **Remove**, **Open window**,
   the plugin's controls, its **Delay** and **Reset**, which puts the controls
   back to the plugin's defaults. A plugin with more controls than the panel
   holds says how many more there are.

A plugin that is slow or misbehaves is bypassed, and the panel says why. Turn FX
off and on to try again. FX is bypassed in the digital voice modes. While a plugin is starting,
NereusSDR may not respond for a moment and transmit is held. A key you were
holding then needs a new press. If NereusSDR stops while a plugin is starting,
that plugin is skipped the next time, until you choose it again.

In a remote window you choose and control the Core's plugins. A plugin's own
window opens only on the computer running the Core. On Linux that window needs
X11. A plugin runs inside NereusSDR, so a faulty one can stop it.

## Noise blankers and adaptive notch

Choose **DSP > NB** to cycle Off, NB and NB2. The detailed controls are at **Setup > DSP > NB/SNB**. **NB1 Threshold** ranges 1-1000 (default 30); a lower value detects weaker impulses and is more aggressive. **Transition**, **Lead**, and **Lag** each range 0.01-2.00 ms (default 0.01 ms): transition controls the fade toward/from zero around an impulse, lead blanks before the detected impulse, and lag remains at zero after it. **NB2 Mode** selects how NB2 fills blanked samples: **Zero**, **Sample & Hold**, **Mean-Hold**, **Hold & Sample**, or **Linear Interpolate**. There is no NB2 threshold control in this page. NB1/NB2 settings are shared by receivers on the same DDC; SNB settings apply to the selected receiver only. **SNB Threshold 1** ranges 2.0-20.0 (default 8.0) and marks candidate outliers relative to running noise power. **Threshold 2** ranges 4.0-60.0 (default 20.0) and confirms candidates; lower values increase aggressive blanking. **Output Bandwidth** ranges 100-96000 Hz (default 6000) and sets the width of audio SNB processes, centered on zero. Change one field at a time and check that wanted peaks remain intact.

Choose **DSP > ANF** to toggle the Automatic Notch Filter on the selected slice. The **Setup > DSP > NR/ANF > ANF** tab, headed **Automatic Notch Filter**, has **Enable ANF** for the same slice setting as the quick toggle, and five settings below it. Each receiver keeps its own.

| ANF setting | Range | Default |
| --- | --- | --- |
| **Taps** | 1 to 1024 | 64 |
| **Delay** | 1 to 1023 | 16 |
| **Gain** | 1 to 1000 | 100 |
| **Leak** | 1 to 1000 | 100 |
| **Position** | **Pre-AGC** or **Post-AGC** | **Pre-AGC** |

The defaults are what ANF has always run with, so it sounds the same until you move one. Note the old value, change one setting, and compare the same tone and the audio around it. In a window connected to an older Core the settings are grayed out until the Core is updated. ANF is separate from manual TNF notches.

## APF for CW reception

For CW reception, choose **CWL** or **CWU**, set the receive filter and pitch, then enable **DSP > APF**. **Setup > DSP > CW** provides the APF enable, center frequency, type, bandwidth and gain; the VFO flag's DSP tab shows the tune, type, bandwidth and gain in CW with APF on. **Type** chooses the filter: **Gaussian** (the default) has steep skirts and does not ring, **Double Pole** keeps nearby signals audible, **Matched** gives the best signal-to-noise ratio when the bandwidth in Hz is about the speed in WPM, and **Bi-Quad** is the Thetis default. Bandwidth runs from 10 to 150 Hz and starts at 150 Hz, and gain from 0 to 10 dB; a very narrow filter delays the audio. **Center Freq** and the flag's tune slider reach 250 Hz either side of your CW pitch. Each receiver keeps its own settings. In a window connected to an older Core, **Type**, **Bandwidth** and **Gain** are grayed out with the reason; enable and tune still work. To switch the filter or step its settings from a key or controller, see [Keys, knobs and controllers](10-customize.md#keys-knobs-and-controllers). The phone Modes page also offers **APF tune**, whose slider works only in CW with APF on, and below it the filter's type, bandwidth and gain. An older Core grays those three and says why. Align the center/tune readback with the desired tone and compare the audio. The CW Setup page can contain unrelated hidden or unavailable keyer/timing items; the presence of a CW receive mode does not establish CW transmit or a built-in keyer. Use the controls the application actually offers.

## Add and adjust tunable notches

Use **DSP > TNF** to enable or bypass the tunable notch filter. To create a notch, use the spectrum's notch context action at the interfering signal, or open **Setup > DSP > TNF** and press **Add**. The spectrum context route targets the frequency under the pointer; the Setup **Add** route creates a row that can be precisely edited. Do not drag a spectrum marker to create a notch unless the displayed build explicitly offers that gesture.

In the TNF table, each row has **Center Frequency (Hz)**, **Width (Hz)**, **Active**, and **Delete**. Change center to place the notch over the unwanted carrier, adjust width only as far as required, and leave **Active** checked to apply it. **Minimum Notch Width** reports the minimum supported width for the current receiver. **Auto-Increase width (if needed) to achieve >100dB attenuation** lets the filter widen a narrower request to meet the stated attenuation. **Visual approximation of notch** affects the spectrum display approximation, not the received audio response. Use the row's Delete action to remove one notch. The notch table is a persistent station-level set fanned out to active receiver channels, not an independent per-slice list. The master TNF switch bypasses all stored notches together; leave individual rows intact for a temporary global bypass.

## Set filter edges and edit the shared preset bank

The active slice's filter edges are independent from the stored preset bank. Use the VFO passband controls or the filter preset buttons to set the current receiver. A normal preset click applies that preset's low/high edges to the active editable receiver. It does not change every slice.

Every receive filter is kept within limits, whether it comes from a drag, a preset, CAT, TCI or a saved layout: at least 10 Hz wide, at most 10 kHz wide, and no edge more than 10 kHz from the carrier. A filter that runs past a limit snaps back to it, and the pan, the flag and the filter controls show the filter that was kept. Dragging the whole passband keeps its width when it reaches a limit. FM is not limited this way. To keep filters from crossing the carrier as well, turn on **File > Settings... > General > Filters > Limit filter edges to sidebands** (off by default). LSB, USB, the CW and digital modes and RADE then stay on their own side, and AM, SAM and DSB keep the carrier inside. Filters already set stay as they are until you next change them. It is a Core setting: a remote window changes it on the Core, and on the phone it is the **Limit filter edges to sidebands** switch in **Setup > General > Filters**. With an older Core the phone shows that page grayed, with the reason.

To edit a preset bank, open **Setup > DSP > Filter Presets**. The bank is a Core/station setting, including when accessed from a remote desktop. Choose the **DSP Mode** whose rows you intend to edit. The table has ten slots per mode and shows **Name**, **Low (Hz)**, **High (Hz)**, **Width (Hz)** and **Reorder**. Edit a row's name or edge values and finish editing the field to save the row. Width is read from the edge values. Reorder controls change the order in which the presets are presented. Confirm the rows again after changing the mode selector. **Reset Selected Row**, **Reset All Rows for This Mode** and **Reset Every Mode to Defaults** restore the default values. A slot you never edited always shows the current default, but a reorder saves all ten slots of that mode, so a mode you once reordered keeps its older values until you reset it.

Use **Reset Selected Row** to restore the selected slot, **Reset All Rows for This Mode** to restore that mode's bank, or **Reset Every Mode to Defaults** to reset the full bank. These actions discard custom bank values; inspect the selected mode/row before reset and verify the table after the confirmation. A stored bank edit is not itself a request to retune every receiver.

Use **Shift-click** on a receive filter preset when you want a one-time **Match RX** operation. It applies the receive preset and copies the resulting passband once to the TX audio filter. For AM, SAM, DSB, FM and DRM the TX range becomes zero to the absolute high edge; other modes use the absolute RX edges in ascending order. The RX change happens first. If the TX settings write is refused, the RX preset remains applied and the TX filter does not change. There is no continuous RX-follow-TX checkbox. On phone, tap **Match RX** in the TX panel or the Modes transmit section to perform the same one-time conversion. See [chapter 14](14-voice-profiles.md) for other TX filter controls.

## DSP Options: buffer and filter tradeoffs

Open **Setup > DSP > Options** and select the RX row for the mode you are using. Each mode group has its own saved RX values and, except CW, TX values. The controls serve different tradeoffs:

| Control | Available values | Effect to compare |
| --- | --- | --- |
| **Buffer Size (IQcomp)** | 64, 128, 256, 512 or 1024 samples | Larger buffers can produce sharper filters, with more interaction latency. |
| **Filter Size (taps)** | 1024, 2048, 4096, 8192 or 16384 taps | More taps sharpen filter skirts, with added CPU work and latency. |
| **Filter Type** | **Linear Phase** or **Low Latency** | Linear Phase has symmetric delay. Low Latency is minimum phase and has less group delay. |

To choose a setting for the current mode:

1. Start off air. Read the current mode group, RX row and values. The Buffer Size group is locked while transmitting; a remote Core can also refuse a change while keyed.
2. If an adjacent signal is entering the receiver passband, first set appropriate filter edges as described in [Set filter edges and edit the shared preset bank](#set-filter-edges-and-edit-the-shared-preset-bank). If you still need sharper skirts, raise **Filter Size (taps)** by one available step and compare the same adjacent-signal condition. Change **Buffer Size (IQcomp)** only when its sharper response is worth the extra interaction delay.
3. If tuning or mode changes feel delayed, compare **Low Latency** with the current filter type. Keep the buffer and tap count fixed during that comparison so the result has one cause.
4. Read back the changed row. Every receiver whose mode is in the edited group takes the change at once; wait for the DSP rebuild and check **Time to last change**. A setting for a mode group that no receiver is in takes effect when a receiver uses that mode.
5. If sharpness, latency, CPU behavior or audio worsens, restore the recorded value and read it back again. Warning icons indicate differences among mode groups, not a failure.

The defaults are 64 samples / 4096 taps / **Low Latency** for SSB/AM, 64 RX and 64 TX samples / 4096 taps / **Low Latency** for FM, 64 / 4096 / **Low Latency** for CW RX, and 64 / 4096 / **Low Latency** for Digital RX/TX. CW has no TX row. Every receiver starts with the values for its mode.

**Enable impulse caching** keeps filter responses in memory to speed later channel rebuilds at the cost of memory. **Keep impulse cache on disk between launches** saves and reloads the cache, which can avoid the first rebuild cost after restart but can create a large cache file. Both take effect on the next radio connect or channel rebuild. **High-resolution filter characteristics in filter graph** shows the computed FIR response instead of a simplified box-shaped passband; it changes the graph, not the selected filter.

## Related controls and availability limits

Setup also contains **AM/SAM** and **FM** receiver sections. Use the enabled AM/FM receive squelch controls only when the corresponding mode is selected. SAM fade and other disabled groups are not enabled by selecting SAM. FM transmit, tone and repeater controls may be absent because FM TX is not implemented in this build. The **DSP > Equalizer** item is not the TX equalizer; use **Tools > TX Equalizer** for transmit audio processing. For TX leveler, ALC, CFC, EQ, VOX and DEXP, see [chapter 14](14-voice-profiles.md).

Quick controls also exist on iPhone/iPad in **Modes** and the **RX** panel. They alter the Core's selected receiver; device-local audio controls affect only phone playback. If a subcontrol is not offered by the Core description, a working parent method does not imply that missing subcontrol is supported.
