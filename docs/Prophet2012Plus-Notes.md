# Prophet 2012 Plus: working notes (8 October 2026)

For use while you try the app for a while. It records what is built, what has and has not been tested on a real Prophet, what to try when something goes wrong, and ideas not done yet.

## Where things are
- The app: `Prophet2012.app` (Apple Silicon, macOS 11 or later). The installed copy is in `~/Applications`.
- Delivery files: the DMG, source zip and manual (PDF and HTML) are in Google Drive, `My Drive/Prophet 2012 plus/Prophet 2012 Plus/`, and also on the Desktop in `Prophet 2012 Plus - latest`.
- Automatic backups (made before every Send and every drum-kit build, newest 20 kept): `~/Library/Application Support/Prophet2012/Backups/`.
- Settings: `~/Library/Application Support/Prophet2012/` (config, views, transfer animation choice, preset names).
- The one-page-per-feature guide is the manual (`Prophet2012Plus-Manual.pdf`).

## Tested on your Prophet, and working
- **Receive (Transfer to PC)**: all six samples, presets, maps and sounds came across. About 6 minutes, each sample done after 2 passes.
- **Send (Transfer to Prophet)**: a disk image (`875-11 Flute Piccolo.hfe`) imported, edited and sent in 200 seconds, with no retries or errors in the log.
- **Disk images**: `.hfe` import works.
- **MIDI both ways**: notes arrive from the Prophet; notes sent from the Mac play on the Prophet.

## Built and looked at on screen, but not tested with real audio or hardware
These compile and open correctly, but nobody has pressed them on a real sample and listened:
- Edit sample card: Reverse, Trim, Normalise, Gain, **EQ** (the curve matches its sliders; the filtered sound has not been heard), **Blend**, **Record**.
- Prophet preview row in the Import window (Original / 15.6 / 31.25 / 41.7 kHz).
- AIFF import (16-bit and 24-bit tested through the Import window and the multisample list; other AIFF variants are coded but untested).
- Drums tab: building a kit, the split key position, velocity layers, the Drum Synth (including 808 Kick), drag and drop.
- Generative presets (Bass, Pad, Lead, Ambient).
- The Macintosh Classic and Prophet 2000 transfer animation has been seen running on screen.

When you try these, the useful questions are: does it sound right, does Undo (⌘Z) bring the original back, and is the result the right size in the Samples page?

## The MIDI receive problem, and what was done
- **Cause:** when the Prophet sends a sample, whole USB-MIDI events (3 bytes each) go missing before the data reaches the Mac. An independent macOS MIDI recorder saw the same short packets as the app, so it is not an app bug. It is the Prophet, the cable or the UltraLite AVB / USB path.
- **The Prophet ignores NAK**, so single packets cannot be re-requested.
- **What the app does now:** with handshake and "Piece samples together from several passes" on (both are on at every start), it keeps every whole packet, carries on to the end, then asks for the sample again and fills the gaps. It also stopped throwing away a good sample because of a stale "invalid packet" count.
- **Sending is not affected.**
- **Ways to make receiving faster:** a different USB MIDI interface, or saving to a Gotek disk and importing the `.hfe`.

## If the Prophet "does not respond"
1. Power-cycle the Prophet and wait until it has fully started.
2. Check cables: interface Out to Prophet MIDI In, Prophet MIDI Out to interface In.
3. Check Options ▸ Config: UltraLite AVB MIDI In and Out, channel 1.
4. Quit the app normally (⌘Q), never force-quit it while a transfer is running: that left the Prophet waiting for the app and unresponsive until it was restarted.
5. Transfer ▸ Send Panic clears the app's side.
6. The Log (View ▸ Show Log) says what happened. Receive retry lines now show packet sizes.

## Studio 440 (7-8 October 2026)
The **Studio 440** tab (Cmd-6) is a guided flow of three steps: **1 Load sounds, 2 Edit, 3 Send or save**. The pads, the memory bar and the display stay in view. It is red, black, grey and white, with dot-matrix (OLED style) readouts.

**Tested on your 440**
- Finding, fetching (repeat passes until whole), playing, saving as WAV, sending to a Prophet slot.
- Opening 440 disk images; saving a disk that loads and plays on the 440.
- **Send audio to 440** (MIDI Sample Dump): sent to an empty slot, read back identical. The 440 refuses a sample when its memory is full (that is a CANCEL from the 440, shown on the display).

**Saving a kit as a disk** now has two routes (step 3): a NEW image (built on a remembered real 440 sound disk) or INTO an existing image (backup copy made first). Both tested on copies of your disks.

**Drag to rearrange** (8 October): sounds can be dragged from pad to pad on the Studio 440 tab, and from slot to slot in the Prophet's Samples list (move, or swap; settings and loop points travel with the sound; undoable). Checked with a real mouse drag in the running app.

**Built, not yet tried on the 440**
- **Hear as 440** is an estimate of how the 440 would play a sound (filter, envelopes, pitch envelope). Compare a few sounds with the real thing and say where it differs.
- The exact scaling of the Kit Builder numbers (Level 0-31, Cutoff 0-99, amounts -99..+99): check a few values once.
- Prophet to 440 conversion (Copy from Prophet, All pads to Prophet).

**Not done**
- 440 sequence and program disks (shown as "not read yet"), 440 hard-disk banks.
- The dot-matrix look is now on the Prophet-side Loop editor numbers (addresses, loop points, size, rate). The Loop waveform and the Edit sample card are unchanged; say if you want the waveform in red/dot style too.

**How the 440 pieces work (for later)**
- The 440 speaks only the MIDI Sample Dump Standard over MIDI: audio, rate and loop points. Everything else (filter, envelopes, names) is on disk, so the Edit step writes disks.
- Disk writer: reuses a real 440 sound disk as the base (descriptor and layout), re-encodes the 512K-word sample RAM, writes up to 32 sound blocks, recomputes the velocity bitmap. The base file is never changed.
- MIDI ports are remembered by name in `~/Library/Application Support/Prophet2012/midiports.txt`, and the audio output in `audiodevice.txt` (found 8 October: a newly connected monitor had moved the saved list position onto the monitor, so nothing was heard through the UltraLite AVB).
- Developer switches: `P2K_DEV_OPEN=s440`, `P2K_S440_STEP=0|1|2`, `P2K_S440_DISK=file`, `P2K_S440_IMPORT=a.wav:b.wav` (+ `P2K_S440_IMPORT_PAD`), `P2K_S440_SAVEKIT=1` with `P2K_S440_BASE` and `P2K_S440_OUT`, `P2K_S440_SENDPADS=30`, `P2K_S440_PORT=UltraLite`, `P2K_S440_DEBUG=1`. Test files kept on the Desktop make the app wait for a macOS permission prompt; keep them elsewhere.

## Studio 440 Sequencer, blank disks and speed (21 October 2026)
- **Sequencer** is now a sub-tab of the Studio 440 tab (Cmd-7 goes straight to it). It reads 440 sequence disks, shows them as a drum grid (click, drag to paint, double-click for a half-velocity hit, right-click to change velocity), plays them from the pads' samples, and saves a sequence disk or MIDI files. Banks view: four banks of eight pads. Row names: click to hear, right-click for a WAV.
- **Disks the program makes:** NEW DISK IMAGE needs no base disk any more; BLANK DISK saves an empty formatted disk (Sample or Seq; the same disk, type undecided). On your 440: saving sounds onto those blank disks worked.
- **Sequence disk format** (worked out from your disk): directory (99 x 32 bytes) and block list (400 words) in sector 5 of tracks, notes in 1 KB blocks chained by the list, everything duplicated on side 1. Written disks read back identically in the program. **Still to confirm on the 440:** TEST E (your sequence rewritten) and TEST F (a new sequence).
- **Studio 440 tab extras:** names stay whole in the app (8 letters on disk), AUTO-ARRANGE PADS (kicks, snares, claps, hats, toms, percussion, cymbals), double-click a pad to play, quitting mid-transfer sends the 440 a cancel.
- **Speed:** idle CPU was 19 to 32 percent. Two causes found by sampling: the interface was woken 50 times a second with a full refresh of every control, and every number display re-raised itself 8 times a second. Fixed: about 4 percent idle, memory down about 55 MB. (Built and measured; installed after your say-so.)
- **Not done:** playing sequences from the program over MIDI to the 440 and Prophet, pitch/pan/level in playback and MIDI export, songs and system settings.

## Known limitations
- The app is ad-hoc signed, not notarised. A new Mac needs System Settings ▸ Privacy & Security ▸ Open Anyway the first time. Notarising needs an Apple Developer ID (see the manual and the steps given earlier).
- The handshake and pieces options are switched on at every start; they are not remembered if you turn them off.
- Reverse, Trim and similar edits apply to the sample and its stereo partner; loop points of the partner are not individually mirrored.
- Some older-style controls (the editable combo boxes in Config and the Edit strip, round radio buttons in Import, scrollbar thumbs) still look different from the flat keycap style.
- Single-sample send ("send only this sample") is not built. A full Send wipes memory first.

## Ideas not done yet (in rough order of value)
1. A "send only the changed sample" option (needs hardware testing with spare disks).
2. Remember the handshake and pieces settings between launches.
3. Receive from a Gotek disk image directly by drag and drop with a progress view.
4. Finish the flat-style tidy-up (radio buttons, remaining combo boxes).
5. Per-sound progress strip (Sample / Loop / Pitch / Mapped).
6. Side-by-side compare of two presets or maps.
7. Velocity-layer wizard for keyboard multisamples.
8. A library browser for finished sounds.
9. Wave Designer extras (draw or import a spectrum, morph).
10. Signed and notarised build, and an Intel build.
11. SoundFont / SFZ multisample import.
12. More Studio 440: sequences, conversion to and from Prophet 2000 disks.

## Developer switches (for testing, not for normal use)
`P2K_TAB`, `P2K_SUBTAB` (start on a page), `P2K_IMPORT_FILE=a.wav:b.wav` (open Import), `P2K_DEV_SAMPLE=file P2K_DEV_OPEN=eq|blend|record` (put a file in sample 1 and open that window), `P2K_TRANSFER_DEMO` / `P2K_TRANSFER_RUN` (show or play the Transfer window), `P2K_EQ_DEMO`, `P2K_DESIGNER`, `P2K_DRUM_SYNTH`.

## Tell me about
Anything that sounds wrong, any button that does nothing, any layout that looks untidy, and any step in your workflow that takes more clicks than it should. Paste the Log for anything involving the Prophet.
