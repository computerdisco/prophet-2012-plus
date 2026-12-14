# Builds docs/Prophet2012Plus-Operation-Manual.html from the chapters of Prophet2012Plus-Manual.html (the reference text), adding the front matter,
# a quick start, a specifications chapter and the screenshots in docs/img. Run:  python3 -I docs/build_operation_manual.py
import re, html, os
D = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(D, 'Prophet2012Plus-Manual.html'), encoding='utf-8').read()
head = src[:src.index('<style>')] + '<style>'
css = src[src.index('<style>') + 7: src.index('</style>')]
css = css.replace('@media print { body { max-width: none; } h2 { page-break-before: auto; } }', '')
css = css.replace('@page { size: A4; margin: 18mm 16mm 18mm 16mm; }', '')
css += '''
  @media print { body { max-width: none; } }
  @page { size: A4; margin: 18mm 16mm 20mm 16mm; @bottom-center { content: counter(page); font: 9pt -apple-system, Helvetica, Arial, sans-serif; color: #5b6070; } @bottom-left { content: "Prophet 2012 Plus  ·  Operation Manual"; font: 8.5pt -apple-system, Helvetica, Arial, sans-serif; color: #8a8f9c; } }
  @page :first { @bottom-center { content: none; } @bottom-left { content: none; } }
  h2 { page-break-before: always; border-top: none; padding-top: 0; margin-top: 0; font-size: 21pt; }
  h2:first-of-type { page-break-before: auto; }
  body { counter-reset: fig; }
  figure { margin: 4mm 0 6mm; page-break-inside: avoid; }
  figure img { width: 100%; display: block; border: 1px solid var(--rule); border-radius: 4px; }
  figcaption { counter-increment: fig; font-size: 9pt; color: var(--muted); margin-top: 1.5mm; }
  figcaption::before { content: "Figure " counter(fig) ".  "; font-weight: 600; color: var(--ink); }
  .cover { padding: 52mm 0 30mm; }
  .cover h1 { font-size: 38pt; }
  .cover .kind { font-size: 17pt; letter-spacing: 3px; text-transform: uppercase; color: var(--red); margin-bottom: 10mm; font-weight: 600; }
  .steps { counter-reset: st; list-style: none; margin-left: 0; padding-left: 0; }
  .steps li { counter-increment: st; position: relative; padding-left: 11mm; margin-bottom: 3.2mm; }
  .steps li::before { content: counter(st); position: absolute; left: 0; top: 0; width: 7mm; height: 7mm; border-radius: 50%; background: var(--ink); color: #fff; text-align: center; line-height: 7mm; font-weight: 600; font-size: 9.5pt; }
  .check li { list-style: none; margin-left: -5mm; } .check li::before { content: "☐  "; }
'''
head = head.replace('User Manual', 'Operation Manual')

chapters = {}                                    # old number -> (title html, body html)
for p in re.split(r'(?=<h2)', src[src.index('<body'):]):
    m = re.match(r'<h2[^>]*>\s*(\d+)\s*&nbsp;\s*(.*?)</h2>(.*)', p, re.S)
    if m:
        body = m.group(3)
        body = re.sub(r'</body>.*', '', body, flags=re.S)
        chapters[int(m.group(1))] = (m.group(2).strip(), body)

order = [1, 'quick', 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 19, 20, 16, 17, 18, 'specs', 21]
newnum = {}; n = 0
for o in order:
    n += 1; newnum[o] = n
oldmap = {k: newnum[k] for k in chapters if k in newnum}

def fix_refs(t):
    return re.sub(r'chapter (\d+)', lambda m: 'chapter %d' % oldmap.get(int(m.group(1)), int(m.group(1))), t)

def fig(img, cap): return '<figure><img src="img/%s.jpg" alt=""><figcaption>%s</figcaption></figure>' % (img, cap)

def after_first_p(body, fighml, after=None):
    i = 0
    if after:
        i = body.index(after)
    j = body.index('</p>', i) + 4
    return body[:j] + '\n' + fighml + body[j:]

# ---- new chapters
quick = '''<p>This chapter takes you from a fresh install to a sound playing on your Prophet. Each step is covered in full in the chapter named beside it.</p>
<ol class="steps">
  <li><b>Install and choose your memory size.</b> Drag the program into Applications and open it. Tell it whether your Prophet has the standard 256KW of sample memory or the 512KW expansion. (Chapter 3.)</li>
  <li><b>Connect and choose your devices.</b> MIDI cables from the Prophet's MIDI In and Out to your interface; then <b>Options ▸ Config</b> to pick the audio and MIDI devices and the Prophet's MIDI channel. (Chapter 3.)</li>
  <li><b>Get a sound in.</b> On <b>Samples</b>, press <b>Import</b> (or drag a WAV file onto the window) and choose a file. The program suggests a sample rate and shows what the sound will cost in memory. (Chapters 5 and 6.)</li>
  <li><b>Shape it.</b> On <b>Sounds</b>, use the <b>Loop Editor</b> to set a loop that does not click, and <b>Analogue Settings</b> for the envelopes and filter. (Chapter 7.)</li>
  <li><b>Arrange it.</b> On <b>Maps</b>, add the sound to a map and drag its zone across the keyboard; on <b>Presets</b>, choose how the maps are played. Or build a whole kit on <b>Drums</b>. (Chapters 8, 9 and 12.)</li>
  <li><b>Transfer it.</b> Save your work first (<b>File ▸ Save</b>), then use the <b>4 Transfer</b> step on the bar and choose <b>Transfer to Prophet</b>. A backup is made automatically. The transfer takes a few minutes; do not interrupt it. (Chapter 13.)</li>
</ol>
<div class="tip"><b>Before every transfer, check:</b>
<ul class="check">
  <li>The Prophet is on and its MIDI In and Out are connected to the interface you chose.</li>
  <li>The MIDI channel in <b>Options ▸ Config</b> is the one the Prophet is set to.</li>
  <li>The memory badge on Samples matches your Prophet (256KW or 512KW) and the bars show that everything fits.</li>
  <li>Your project is saved.</li>
</ul></div>
<p>To read sounds back from the Prophet instead, use <b>Transfer to PC</b>, then save the result as soon as it finishes.</p>'''

specs = '''<h3>The program</h3>
<table>
<tr><th>Item</th><th>Detail</th></tr>
<tr><td>Platform</td><td>macOS 11 or later, Apple silicon (arm64). Signed for your own Mac, not notarised.</td></tr>
<tr><td>Prophet 2000 / 2002</td><td>16 samples in two banks. Sample memory 256KW (two banks of 128K words) or 512KW (two banks of 256K) with the expansion. Samples are 12-bit and play at 15.625, 31.25 or 41.667 kHz. Maps 1 to G, each holding up to eight sounds.</td></tr>
<tr><td>Files it reads and writes</td><td>Project files (<code>.p2k</code>); Prophet 2000 and Studio 440 disk images (<code>.hfe</code>, <code>.img</code>); WAV and AIFF audio; standard MIDI files (Studio 440 sequences).</td></tr>
<tr><td>Backups</td><td>Saved automatically before every send to the Prophet and before a disk image is overwritten.</td></tr>
</table>
<h3>The Studio 440 tab</h3>
<table>
<tr><th>Item</th><th>Detail</th></tr>
<tr><td>Sounds</td><td>32 sound slots (pads), two parameter sets each (A and B). Sample memory 512KW on a two-sided disk, 256KW on a one-sided disk. Sample rates 15.625, 31.25 and 41.667 kHz. Names up to eight letters on disk.</td></tr>
<tr><td>Live transfer</td><td>MIDI Sample Dump Standard, on a 440 with operating system 2.30 or later. Sounds only; filters, envelopes and names are on disk.</td></tr>
<tr><td>Disks</td><td>Two-sided Gotek <code>.hfe</code> images with 80 tracks. Sound disks and sequence disks are read; both are written, and blank formatted disks can be saved.</td></tr>
<tr><td>Sequences</td><td>Up to 99 per disk, 24 clicks to the quarter note, sequence memory of 400 blocks of 1&nbsp;KB. Pad hits, MIDI notes and other MIDI events are kept; songs and system settings are not edited.</td></tr>
</table>
<h3>Where things are kept</h3>
<p>Settings, MIDI and audio device names, backups and the Studio 440 log are in <code>~/Library/Application Support/Prophet2012/</code>.</p>'''

# ---- assemble chapter bodies (old text, with figures)
B = {k: fix_refs(v[1]) for k, v in chapters.items()}
T = {k: v[0] for k, v in chapters.items()}
B[4] = after_first_p(B[4], fig('samples', 'The Samples tab with one sample imported: the memory bars for each bank, the sample list, and the buttons along the bottom.'))
B[3] = after_first_p(B[3], fig('bar', 'The workflow bar above the tabs: 1 Get sounds, 2 Shape, 3 Arrange, 4 Transfer. The current step is lit; the Studio 440 sits apart at the right.'), after='<h3>The workflow bar</h3>')
B[6] = after_first_p(B[6], '', after='<h3>Loop Editor</h3>') if False else B[6]
if '<h3>Loop Editor</h3>' in B[6]: B[6] = after_first_p(B[6], fig('loop', 'The Loop Editor (here with no sound assigned): the waveform with its loop flags, the sample area, the sustain and release loops, and the edit tools.'), after='<h3>Loop Editor</h3>')
if '<h3>Sample Configuration</h3>' in B[6]: B[6] = after_first_p(B[6], fig('config', 'Sample Configuration: the sample settings for the selected sound.'), after='<h3>Sample Configuration</h3>')
if '<h3>Analogue Settings</h3>' in B[6]: B[6] = after_first_p(B[6], fig('analogue', 'Analogue Settings: the volume and filter envelopes and the filter.'), after='<h3>Analogue Settings</h3>')
B[7] = after_first_p(B[7], fig('maps', 'The Maps tab: the sixteen maps, the envelopes shared by a map, and the key map with its keyboard. Add a sound to the map, then drag its zone along the keyboard.'))
B[8] = after_first_p(B[8], fig('presets', 'The Presets tab.'))
B[11] = after_first_p(B[11], fig('drums', 'The Drums tab with a synthesised kit: sixteen pads with their waveforms, the two bank memory bars and the kit settings.'))
B[19] = after_first_p(B[19], fig('s440', 'The Studio 440 tab, Sounds and kit: the pads, the sound memory bar, the display and the four ways to load sounds.'))
B[20] = after_first_p(B[20], fig('seq', 'The Sequencer: a sequence from a 440 disk as a drum grid, with the sequence list, its settings, the sounds for playback and the disk buttons.'))

welcome = B[1]
before = '''<p>The <b>Prophet 2012 Plus</b> operation manual explains how to run the program from start to finish: connecting your sampler, bringing sounds in, shaping, arranging and sending them, and keeping your work safe. Read <b>Chapter 2, Quick start</b> first; use the later chapters as a reference for each tab.</p>
<h3>What you need</h3>
<ul>
  <li>A Mac with Apple silicon, running macOS 11 or later.</li>
  <li>A Sequential Prophet 2000 or 2002 sampler, and a MIDI interface with two MIDI cables (the Prophet's MIDI In and MIDI Out).</li>
  <li>Optional: a Gotek floppy emulator and a Sequential Studio 440 for the Studio 440 tab.</li>
</ul>
<h3>Safe use</h3>
<ul>
  <li><b>Send to Prophet clears the sampler's sample memory first.</b> The program asks before it starts and saves a backup copy of everything automatically.</li>
  <li><b>Do not quit or force-quit the program during a transfer.</b> If you quit while the Studio 440 is mid-transfer, the program asks and tells the 440 to cancel so it is not left waiting.</li>
  <li>Save your project (<b>File ▸ Save</b>) before a send, and save a receive as soon as it finishes.</li>
</ul>
<h3>About the program</h3>''' + welcome.replace('</h2>', '')

def h2(n, title): return '<h2>%d &nbsp; %s</h2>\n' % (n, title)

parts = []
for o in order:
    nn = newnum[o]
    if o == 1: parts.append(h2(nn, 'Before you begin') + before)
    elif o == 'quick': parts.append(h2(nn, 'Quick start') + quick)
    elif o == 'specs': parts.append(h2(nn, 'Specifications and limits') + specs)
    elif o == 2: parts.append(h2(nn, 'Installing and connecting') + B[o])
    elif o == 21: parts.append(h2(nn, 'Credits and notes') + B[o])
    else: parts.append(h2(nn, T[o]) + B[o])

toc_items = []
for o in order:
    t = {1: 'Before you begin', 'quick': 'Quick start', 'specs': 'Specifications and limits', 2: 'Installing and connecting', 21: 'Credits and notes'}.get(o)
    if t is None: t = re.sub(r'<[^>]+>', '', T[o])
    toc_items.append('<li>%d &nbsp; %s</li>' % (newnum[o], html.escape(html.unescape(t)).replace('&amp;', '&amp;')))

cover = '''<body>
<div class="cover">
  <div class="kind">Operation manual</div>
  <h1>Prophet 2012 Plus</h1>
  <div class="sub">Editor and librarian for the Sequential Prophet 2000 and 2002<br>with Studio 440 tools</div>
  <div class="ver">Version 2.0 (V2) &nbsp;·&nbsp; December 2026<br>For macOS on Apple silicon</div>
</div>
<div class="toc">
  <h2 style="page-break-before:auto">Contents</h2>
  <ol>
''' + '\n'.join(toc_items) + '''
  </ol>
</div>
'''
out = head + css + '</style>\n</head>\n' + cover + '\n'.join(parts) + '\n</body>\n</html>\n'
open(os.path.join(D, 'Prophet2012Plus-Operation-Manual.html'), 'w', encoding='utf-8').write(out)
print('chapters:', len(order))
