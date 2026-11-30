#!/usr/bin/env python3
"""Regenerate the reviewed, operator-facing MadModem help pages.

The navigation is kept from each language project.  Page bodies are complete
translations: never build prose by replacing individual English words.
"""
from __future__ import annotations

import re
from pathlib import Path
from cw_neural_help import HELP as CW_NEURAL_HELP


ROOT = Path(__file__).resolve().parents[1]
HELP = ROOT / "docs" / "help"
VERSION = (ROOT / "MADMODEM_VERSION.txt").read_text(encoding="utf-8").strip()

LANGUAGE_NAMES = {
    "en": "English",
    "it": "Italiano",
    "fr": "Français",
    "de": "Deutsch",
    "no": "Norsk",
    "cs": "Čeština",
}


PAGES: dict[str, dict[str, tuple[str, str]]] = {'en': {'waterfall.html': ('Waterfall and markers',
                           '<h1>Waterfall and markers</h1>\n'
                           '<p>The waterfall shows the audio passband used by the selected mode. Left-click a signal '
                           'to move the RX marker; in FT4/FT8, right-click moves the TX marker. Optional FT and RTTY '
                           'labels can be shown over the spectrum.</p>\n'
                           '<h2>Zoom and movement</h2><p>Use the mouse wheel to zoom around the pointer. Shift+wheel, '
                           'a horizontal wheel or middle-button drag pans the visible range. Left double-click '
                           'restores the full passband. Markers and overlays remain tied to their real audio '
                           'frequencies.</p>\n'
                           '<h2>CW and RTTY skimmers</h2><p>Skimmer text and CQ labels are controlled from the '
                           'respective Mode panel. Text uses separate vertical columns, CQ calls use labels. Zoom to '
                           'make room for crowded signals. The RTTY selected-station text trail is replaced while '
                           'Skimmer is enabled. Neither display starts a transmission or writes a QSO.</p>\n'
                           '<p>Drag the horizontal divider above the waterfall to change its height. Taller views show '
                           'more characters per skimmer column; the height is remembered. The full 100–3000 Hz scale '
                           'uses ticks at 100, 400, 700, 1000, 1400, 1800, 2200, 2600 and 3000 Hz. Zoomed views use '
                           'rounded frequencies at their actual positions.</p>'),
        'text_modes.html': ('Text modes',
                            '<h1>Text modes</h1>\n'
                            '<h2>RTTY: selected station</h2><p>Select the baud/shift preset and normal or reverse '
                            'polarity, then place Mark/Space on the signal. The terminal, AFC, macros and contest form '
                            'refer to this selected pair. Choose a custom preset only when the transmitting station '
                            'uses different parameters. The selected-station text trail is optional.</p><h2>RTTY band '
                            'skimmer</h2><p>Enable <b>Skimmer</b> and choose <b>Text</b> or <b>CQ calls only</b> '
                            'beside it. <b>Channels</b> limits simultaneous receivers to 2–16 (default 12). Each '
                            'acquired pair has independent Baudot letters/figures and character timing. All use the '
                            'chosen baud, shift and polarity; this is not an automatic detector of mixed RTTY '
                            'formats.</p><p>The scanner covers 100–3500 Hz of received audio. It tracks pair frequency '
                            'while preserving the shift. Text scrolls vertically beside each pair; CQ view requires '
                            'two matching callsigns in CQ context. Neighbouring text and Mark/Space traces are kept '
                            'clear; <b>+N · zoom</b> means some columns need more space. Radio filters, overlapping '
                            'pairs, QRM and decoding errors limit the result. Use a wider radio filter to receive '
                            'several stations.</p><p>Skimmer output does not select a correspondent, fill or save a '
                            'QSO, move the rotator or start TX. Click the desired pair and check the selected terminal '
                            'before using the reply macro. Clear RX, a frequency change, a changed format or missing '
                            'audio resets the affected tracking. Skimmer text is cleared after local TX. Turning '
                            'Skimmer off restores the optional selected-station trail.</p><h2>Macros and '
                            'contest</h2><p>The waterfall macro buttons work outside contest mode as well. In Contest, '
                            'select the contest and verify your exchange before preparing the reply. Check the '
                            'correspondent and received exchange in the QSO form before logging.</p><h2>PSK, MFSK and '
                            'Feld Hell</h2><p>Select the mode, tune its marker and start RX. Baud rate, filter and AFC '
                            'controls depend on the mode. Macros use your station identity from Settings.</p>'),
        'scheduler.html': ('Scheduler',
                           '<h1>Scheduler</h1>\n'
                           '<p>The scheduler applies a daily UTC plan of band and dial-frequency changes through CAT. '
                           'Each entry specifies a time, operating group and frequency; FT4/FT8 entries may use the '
                           'standard frequency for the selected band.</p>\n'
                           '<h2>Safe QSY</h2><p>A scheduled change waits while TX or an FT QSO is active. It changes '
                           'only the radio frequency/band and never starts a transmission. If CAT is disabled or '
                           'disconnected, the entry is reported and the radio is not tuned.</p>\n'
                           '<p>Enable the plan separately for each supported mode group. The Mode tab shows whether '
                           'the plan is enabled and whether a QSY is pending.</p>'),
        'troubleshooting.html': ('Troubleshooting',
                                 '<h1>Troubleshooting</h1>\n'
                                 '<h2>No receive decodes</h2><p>Confirm that RX is running, the correct audio input is '
                                 'selected and the level is above the noise floor without clipping. Place the mode '
                                 'marker on the signal. FT4/FT8 also require an accurate UTC clock.</p>\n'
                                 '<h2>CAT or band change does not work</h2><p>Check the Hamlib model, port or network '
                                 'address and use the CAT read test. Selecting an FT band tunes the standard dial '
                                 'frequency only while CAT is connected.</p>\n'
                                 '<h2>TX does not start</h2><p>Configure a valid callsign and locator under Settings → '
                                 'User/QTH. Then verify the TX audio device, PTT method and radio data-mode routing. '
                                 'The Runtime log records the reason for a blocked FT transmission.</p>\n'
                                 '<h2>Rotator does not move</h2><p>Use a rotator connection separate from radio CAT, '
                                 'confirm its mechanical limits and check the MOV/RDY indicators. Never bypass a '
                                 'reported limit or emergency stop.</p>'),
        'rotator.html': ('Rotator',
                         '<h1>Rotator</h1>\n'
                         '<p>Rotator control is independent from radio CAT. Rotator 1/2/3 each has its own Hamlib '
                         'connection, mechanical geometry, limits, park position and band assignments.</p>\n'
                         '<h2>Pointing</h2><p>Enter a Maidenhead locator, country/DXCC or prefix to calculate bearing '
                         'and distance from your QTH. Manual azimuth/elevation, QSO tracking and Moon/EME tracking use '
                         'the active profile.</p>\n'
                         '<h2>Geometry and calibration</h2><p>Choose the real azimuth scale, including 360° '
                         'North/South stop, Yaesu 450° overlap or a custom range. Auto-calibration updates the '
                         'measured motion rate. Automatic peak search stays inside the configured AZ/EL span and '
                         'pauses during TX.</p>\n'
                         '<h2>Signal peak tracking</h2><p>When QSO tracking is active, a band row with <strong>Auto '
                         'peak</strong> enabled can refine the geometric bearing from a real received signal. MadModem '
                         'uses discrete, rate-limited probes rather than continuous conical motion: at most 5 '
                         'measurements on an azimuth-only rotor or 7 on Alt-Az, with at least 90 seconds between '
                         'cycles. Pattern search is the recommended low-wear default; Golden section is available only '
                         'for azimuth-only systems and Nelder-Mead only for Alt-Az. A valid QSO callsign and '
                         'Maidenhead locator are required. The search stops before local TX and returns to the logical '
                         'QSO target after PTT is released.</p>\n'
                         '<h2>Status and safety</h2><p>MOV means moving; RDY means connected and stopped. The navball '
                         'shows current pointing, the TG target and mechanical overlap. Verify limits, cable wrap and '
                         'an accessible stop before automatic movement.</p>\n'
                         '<h2>Manual control and memories</h2><p>Manual operation is the default. Use the '
                         'azimuth/elevation fields or sliders, check the target and press Go. Edit the name and angles '
                         'of each of the four memories directly; the antenna need not move to define a memory. Recall '
                         'a saved position, then press Go to move the rotor. Enable QSO tracking explicitly if '
                         'automatic pointing is wanted; geometric bearing is not necessarily the strongest signal '
                         'direction. Select a standard serial baud rate matching the controller.</p>'),
        'logbook_map.html': ('Logbook and map',
                             '<h1>Logbook and map</h1>\n'
                             '<p>The ADIF logbook stores contacts from every QSO-capable mode. Search and filter by '
                             'callsign, band, mode, locator or UTC interval, then export all results or only the '
                             'selected records.</p>\n'
                             '<p><strong>UDP QSO logging:</strong> in Settings → Logbook, enable <em>Send logged QSOs '
                             'to UDP server</em> and set the destination address and port (default 127.0.0.1:2237). '
                             'After a QSO is successfully appended to the local ADIF log, MadModem sends a '
                             'WSJT-X/JTDX-compatible Logged ADIF UDP message. UDP failure never cancels the local log '
                             'entry.</p>\n'
                             '<p>The QSO map can show the online or offline background, Maidenhead grid, station '
                             'markers and paths from your QTH. Use the single Layers button to choose what is visible. '
                             'A selected locator can also become the active rotator target.</p>\n'
                             '<h2>Export a selection or a contest</h2><p>Open the logbook with Ctrl+L or the FT Open '
                             'logbook button. Filter the table, select the required rows and choose Export selected '
                             'for an ADIF subset; choose filtered/all scope only when that is intended. For Cabrillo, '
                             'use contest export and select an edition by contest name and dates. The list is built '
                             'from recognized logbook entries; sessions in the same edition are grouped. Review the '
                             'listed QSOs, exclude unwanted rows and resolve missing exchanges or ambiguous '
                             'assignments before saving. An unrecognized entry needs correct '
                             'contest/date/mode/exchange data; export does not invent them.</p>\n'
                             '<p>Underlining recognises callsign-shaped text; colours reflect the local logbook, not '
                             'QRZ validation. Select a call in RX text or the QSO form to display the QRZ panel at '
                             'lower right. Open the QRZ page directly, or connect an account with QRZ XML access for '
                             'station details. Only the username is saved: the password and session stay in memory '
                             'until MM closes. Lookups are asynchronous and cached for ten minutes. QRZ data does not '
                             'prove correct decoding or current operating location and never overwrites QSO fields or '
                             'moves the rotator.</p>'),
        'audio_cat_ptt.html': ('Audio, CAT and PTT',
                               '<h1>Audio, CAT and PTT</h1>\n'
                               '\n'
                               '<h2>Audio, PTT and CAT</h2><p>The Audio / PTT / CAT tab contains audio devices, PTT '
                               'method, CAT polling, Hamlib rig model and safe tests. CAT test reads frequency and '
                               'never keys PTT.</p>\n'
                               '<h2>FT4/FT8 Split Operation</h2><p>The Radio/CAT settings offer <b>None</b>, '
                               "<b>Rig</b> and <b>Fake It</b>. Rig uses the transceiver's native split through Hamlib, "
                               'which owns the physical VFO/bank mapping; Fake It temporarily retunes the current VFO '
                               'before TX and restores it after PTT. Both require CAT and keep the generated FT TX '
                               'audio between 1500 and 2000 Hz by moving the dial in 500 Hz steps.</p>\n'
                               '<h2>Ports and radio filters</h2><p>Select the actual Hamlib maker and model, then '
                               'choose or type the CAT serial port and select a standard baud rate matching the radio. '
                               'CAT PTT uses that connection; the separate PTT serial port is for RTS/DTR control and '
                               'is not the CAT model number. Avoid opening the same serial port independently for CAT '
                               'and serial PTT. Test CAT reads before TX. Receive mode and filter width reported by '
                               'supported radios inform the display; they cannot restore audio removed by the radio '
                               'filter. AFSK audio TX and hardware FSK/CW keying are different paths: verify the radio '
                               'data input and mode routing.</p>'),
        'radio_telescope.html': ('Radio Telescope',
                                 '<h1>Radio Telescope</h1><p>Radio Telescope is a receive-only mode that maps relative '
                                 'radio-noise power across the visible Alt-Az sky. It commands a configured rotator '
                                 'and stores one integrated measurement for each beam-sized hexagonal cell.</p>\n'
                                 '<h2>Before scanning</h2><ol><li>Configure and test the Alt-Az rotator profile, '
                                 'limits, rest position and emergency stop.</li><li>Enter the antenna beam width in '
                                 'the rotator profile; it determines the hexagonal sampling size.</li><li>Choose lower '
                                 'and upper audio frequencies, settling time and integration time.</li><li>Confirm '
                                 'that the receiver, audio input and selected band are correct.</li></ol>\n'
                                 '<h2>Running a scan</h2><p>Start Scan first returns the antenna to the required '
                                 'initial position when necessary. The controller points to the centre of each cell, '
                                 'waits for mechanical settling, integrates the selected audio band and records the '
                                 'result. Endpoint handling, direction reversal and return to the pre-scan position '
                                 'depend on the active rotator profile and scan settings.</p>\n'
                                 '<h2>Map and data</h2><p>The live map uses semi-transparent adjacent hexagons over '
                                 'the degree grid. Measurements are normalized on a logarithmic scale for the colour '
                                 'map. Use the sample list and CSV export for numerical analysis; Reset Map clears the '
                                 'current scan data.</p>\n'
                                 '<h2>Safety</h2><p>The mode does not transmit, but it can move a large antenna system '
                                 'automatically. Never start a scan until azimuth/elevation limits, cable wrap, '
                                 'obstructions and an accessible stop method have been verified. When no rotator is '
                                 'connected, MadModem must report the condition instead of pretending that a physical '
                                 'scan occurred.</p>'),
        'ft8_ft4.html': ('FT4 / FT8',
                         '<h1>FT4 / FT8</h1>\n'
                         '<p>Select a band to tune a connected radio to the standard FT dial frequency. Green marks RX '
                         'and red marks TX on the waterfall; double-click a decoded line to select the correspondent '
                         'and prepare the standard message sequence.</p>\n'
                         '<h2>QSO timing</h2><p>During an active QSO, FT8 and FT4 first decode a bounded group around '
                         "the correspondent's audio frequency. A reply containing both callsigns can therefore reach "
                         'the sequencer before the rest of the passband has finished. If that focused group misses, '
                         'normal wideband decoding continues.</p>\n'
                         '<h2>Sequence display</h2><p>The clock shows the current period and time to the next TX. The '
                         'compact banner distinguishes RX, a message waiting for its slot, the next scheduled TX and a '
                         'transmission currently on air.</p>\n'
                         '<h2>Station and diagnostics</h2><p>Configure a valid My Call and My Locator in Settings → '
                         'User/QTH before transmitting. Use Runtime log for slot, decoder, CAT and PTT diagnostics. '
                         'Analyze WAV decodes a recording without arming PTT or the TX scheduler.</p>\n'
                         '<h2>Split Operation</h2><p>With CAT enabled, Split Operation keeps the sound-card TX tone in '
                         'the clean 1500–2000 Hz range while preserving the RF frequency selected by the red TX '
                         'marker. For example, a 900 Hz marker becomes 1900 Hz audio with a −1000 Hz CAT dial shift; '
                         "2300 Hz becomes 1800 Hz audio with a +500 Hz shift. <b>Rig</b> uses the transceiver's native "
                         "split through Hamlib; Hamlib maps the logical TX side onto the radio's actual VFO/bank "
                         'topology. <b>Fake It</b> retunes the current VFO at each TX/RX transition. If the requested '
                         'CAT transaction fails, TX is aborted rather than silently falling back.</p>\n'
                         '<h2>CQ and logbook</h2><p>Use the CQ target selector for a general CQ or a directed call '
                         'such as DX, USA or JA. Inspect the prepared message before enabling TX. The Open logbook '
                         'button in the FT panel, or Ctrl+L, opens recorded contacts. A pending message is not proof '
                         'that audio was transmitted: check the TX state and Runtime log if a slot is missed. Stop '
                         'cancels transmission and pending starts.</p>'),
        'cw.html': ('CW / Morse',
                    '<h1>CW / Morse</h1>\n'
                    '<h2>Two selected receivers</h2><p>Left-click the waterfall for green RX A; right-click to enable '
                    'or tune blue RX B. Each receiver has an independent terminal, clear button, Auto/manual WPM, AFC '
                    'and receive filter. Auto WPM acquires the signal speed; manual WPM is useful when the speed is '
                    'known. A filter that is too narrow or off-centre can remove keying information.</p>\n'
                    '<h2>Band skimmer</h2><p>Enable <b>Skimmer</b> in the CW panel and choose <b>Text</b> or <b>CQ '
                    'calls only</b> alongside it. Up to 16 independent carriers are decoded in the received audio '
                    'passband from 100 to 3500 Hz. Each has its own automatic timing and frequency tracking. RX A/B '
                    'remain available.</p><p>Text scrolls vertically beside each carrier, with the newest character at '
                    'the bottom. Columns avoid neighbouring traces and text. If there is insufficient room, <b>+N · '
                    'zoom</b> reports hidden columns: zoom around the signals to separate them. CQ view requires two '
                    'matching callsigns in CQ context; a reply alone is not a CQ. A label is an aid, not a verified '
                    'log entry.</p>\n'
                    '<h2>Radio, TX and diagnostics</h2><p>The skimmer sees only audio passed by the radio. A 250 Hz CW '
                    'filter cannot supply the whole 3 kHz band; use a wider receive passband for multiple signals, or '
                    'a narrow filter for one difficult station. USB-D and CW can have different passbands and audio '
                    'routing. Centre the signal in the actual filter before judging sensitivity.</p><p>The six macro '
                    'buttons use normal text macros or the active CW contest profile. During CW audio TX, the '
                    'character highlight follows playback progress. Diagnostics show the selected receiver without '
                    'changing its decisions. File → Start RX audio recording (Ctrl+Shift+R) records the normalized '
                    'mono input for later analysis. Noise, fading and overlapping signals can still cause missed or '
                    'incorrect characters.</p>\n'
                    '<p>The band skimmer runs in a separate worker with a bounded audio queue. Its capacity adapts '
                    'from 2 to 16 receivers to leave processing headroom. Overload discards only skimmer history, '
                    'never RX A/B history. The CW status shows the current channel limit and skimmer overrun '
                    'count.</p>\n'
                    '<p>Open CW transmission in the CW mode panel. Choose Audio tone over SSB/Data for the existing '
                    'audio method, or Serial KEY (RTS/DTR) for a wired CW keying interface. Select the actual COM port '
                    'and KEY line, put the radio in CW, and enable BK-IN if no PTT line is selected. The optional '
                    'other line on the same port provides PTT with configurable lead/tail; KEY and PTT must use '
                    'different lines. Serial KEY sends no TX audio and bypasses audio-CW CAT mode forcing, so it does '
                    'not switch the radio to USB-D. WPM, text and contest macros remain shared with audio CW; '
                    'current-character highlighting follows KEY edges. USB and OS timing do not guarantee full QSK or '
                    'hardware-keyer accuracy.</p>\n'
                    '<p>A dedicated KEY port keeps CAT available. To share its CAT serial port, first set CAT '
                    'handshaking to None and force both DTR and RTS OFF in Audio/PTT/CAT. MM closes CAT exclusively '
                    'during the message and reconnects after the KEY worker closes the port. Stop interrupts a '
                    'dot/dash wait and attempts KEY/PTT release. Missing release confirmation blocks further TX; '
                    'reconnect the interface and press Stop to retry OFF only. A timing overrun stops the message '
                    'instead of sending catch-up bursts. Test wiring and timing on the actual radio before contest '
                    'use.</p>'),
        'index.html': ('MM Help',
                       '<h1>MadModem help</h1><p>MadModem combines digital modes, audio/CAT/PTT, FT4/FT8, rotator '
                       'control, Radio Telescope, scheduler, logbook and QSO mapping in one Qt '
                       "interface.</p><ul><li><a href='quickstart.html'>Quick start</a></li><li><a "
                       "href='audio_cat_ptt.html'>Audio, CAT and PTT</a></li><li><a href='waterfall.html'>Waterfall "
                       "and markers</a></li><li><a href='text_modes.html'>Text modes</a></li><li><a href='cw.html'>CW "
                       "/ Morse</a></li><li><a href='ft8_ft4.html'>FT4 / FT8</a></li><li><a "
                       "href='rotator.html'>Rotator</a></li><li><a href='radio_telescope.html'>Radio "
                       "Telescope</a></li><li><a href='scheduler.html'>Scheduler</a></li><li><a "
                       "href='logbook_map.html'>Logbook and map</a></li><li><a "
                       "href='troubleshooting.html'>Troubleshooting</a></li></ul>"),
        'quickstart.html': ('Quick start',
                            '<h1>Quick start</h1>\n<h2>First session</h2><ol><li>Install the package matching your system, or extract a portable archive. On Linux portable, start AppRun.</li><li>Set your callsign and locator in Settings → User/QTH.</li><li>In Audio / PTT / CAT select input/output, the real radio model and connection parameters. Test CAT reads, then check PTT and audio routing at a suitable low power.</li><li>Choose the mode and start RX. Set the audio level below clipping, then tune the waterfall marker. Keep the computer UTC clock synchronized for FT4/FT8.</li><li>Prepare and check the TX message before enabling TX. Stop cancels TX and pending starts.</li><li>Use Skimmer in CW or RTTY to monitor several received signals, with Text or CQ display. A narrow radio filter limits the scanned band.</li><li>Open the logbook with Ctrl+L. Filter/select contacts for ADIF export, or select the contest edition and review its QSO preview for Cabrillo.</li><li>Windows can be resized from edges and corners. Before replacing a portable copy, preserve settings.mad, ADIF logs and recordings.</li></ol>\n<h2>Updates</h2><p>At startup MM checks stable releases on l-papadopol/MM on GitHub. Help offers a manual check and a switch to disable startup checks. Drafts, prereleases and versions equal to or older than the running version are ignored. Confirm the download and then confirm closing MM to apply it. Stop TX and automatic operation first. Downloads require a matching package and SHA256SUMS.txt. Managed installations open their native installer; license and system permission dialogs still apply. Portable copies stay portable: a complete backup is kept beside the program folder, settings and logbooks are preserved, and MM restarts after a bounded version check. If that check fails, the helper restores the previous folder. Keep the backup until the update has been tested. Windows keeps the current portable CPU variant; installers choose automatically. Automatic Linux selection supports Ubuntu 24.04 and Fedora 43 only. Starting with source R4, automatic tags such as build-0.6.4-N are also accepted: clear pre-release and enable Latest on GitHub. The tag can stay unchanged. A higher public version is required; another build of the same version does not trigger an update. Older clients need a numeric tag or one manual installation.</p>')},
 'it': {'waterfall.html': ('Waterfall e marker',
                           '<h1>Waterfall e marker</h1>\n'
                           '<p>Il waterfall mostra la banda audio usata dal modo selezionato. Un clic sinistro sul '
                           'segnale sposta il marker RX; in FT4/FT8 il clic destro sposta il marker TX. Le etichette '
                           'FT e RTTY sullo spettro sono opzionali.</p>\n'
                           '<h2>Zoom e spostamento</h2><p>La rotella ingrandisce attorno al puntatore. Maiusc+rotella, '
                           "la rotella orizzontale o il trascinamento col tasto centrale spostano l'intervallo "
                           "visibile. Un doppio clic sinistro ripristina l'intera banda. Marker e sovraimpressioni "
                           'restano legati alla frequenza audio reale.</p>\n'
                           '<h2>Skimmer CW e RTTY</h2><p>Testi e nominativi CQ dello skimmer si controllano nel '
                           'rispettivo pannello Modo. Il testo usa colonne verticali distinte; i CQ usano etichette. '
                           'Ingrandisci per dare spazio ai segnali vicini. Con Skimmer attivo viene sostituita la scia '
                           'RTTY della stazione selezionata. Queste visualizzazioni non avviano TX e non registrano '
                           'QSO.</p>\n'
                           '<p>Trascina il separatore orizzontale sopra il waterfall per cambiarne l’altezza. Una '
                           'vista più alta mostra più caratteri per colonna dello skimmer; l’altezza viene ricordata. '
                           'La scala completa 100–3000 Hz usa tacche a 100, 400, 700, 1000, 1400, 1800, 2200, 2600 e '
                           '3000 Hz. Le viste ingrandite usano frequenze arrotondate nelle posizioni reali.</p>'),
        'text_modes.html': ('Modi testuali',
                            '<h1>Modi testuali</h1>\n'
                            '<h2>RTTY: stazione selezionata</h2><p>Scegli il preset baud/shift e la polarità normale o '
                            'inversa, poi porta Mark/Space sul segnale. Terminale, AFC, macro e scheda contest '
                            'riguardano questa coppia. Usa un preset personalizzato solo se la stazione trasmette con '
                            'parametri diversi. La scia testuale della stazione selezionata è '
                            'facoltativa.</p><h2>Skimmer RTTY di banda</h2><p>Abilita <b>Skimmer</b> e scegli accanto '
                            '<b>Testo</b> o <b>Solo CQ</b>. <b>Canali</b> limita i ricevitori simultanei a 2–16, con '
                            'valore iniziale 12. Ogni coppia acquisita mantiene stato lettere/cifre Baudot e '
                            'temporizzazione propri. Tutte usano baud, shift e polarità scelti: non è un riconoscitore '
                            "automatico di formati RTTY diversi.</p><p>La scansione copre l'audio ricevuto fra 100 e "
                            '3500 Hz. Insegue la frequenza della coppia preservando lo shift. Il testo scorre '
                            'verticalmente accanto a ogni coppia; la vista CQ richiede due nominativi concordanti nel '
                            'contesto CQ. Testi e tracce Mark/Space vicini restano liberi; <b>+N · zoom</b> indica '
                            'colonne che richiedono più spazio. Filtri radio, coppie sovrapposte, QRM ed errori di '
                            'decodifica limitano il risultato. Usa un filtro radio più ampio per ricevere più '
                            'stazioni.</p><p>Lo skimmer non seleziona il corrispondente, non compila o salva QSO, non '
                            'muove il rotore e non avvia TX. Clicca sulla coppia desiderata e controlla il terminale '
                            'selezionato prima della macro di risposta. Cancella RX, cambio frequenza, cambio formato '
                            "o audio mancante azzerano l'inseguimento interessato. Il testo skimmer viene cancellato "
                            'dopo il TX locale. Disabilitando Skimmer torna disponibile la scia facoltativa della '
                            'stazione selezionata.</p><h2>Macro e contest</h2><p>I pulsanti macro del waterfall '
                            'funzionano anche fuori contest. In Contest scegli la gara e verifica il tuo scambio prima '
                            'di preparare la risposta. Controlla corrispondente e scambio ricevuto nella scheda QSO '
                            'prima di registrare.</p><h2>PSK, MFSK e Feld Hell</h2><p>Scegli il modo, sintonizza il '
                            "marker e avvia RX. Velocità, filtro e AFC dipendono dal modo. Le macro usano l'identità "
                            'di stazione delle Impostazioni.</p>'),
        'scheduler.html': ('Pianificatore',
                           '<h1>Pianificatore</h1>\n'
                           '<p>Il pianificatore applica via CAT un programma giornaliero UTC di cambi banda e '
                           'frequenza. Ogni riga indica ora, gruppo operativo e frequenza; per FT4/FT8 si può usare la '
                           'frequenza standard della banda scelta.</p>\n'
                           '<h2>Cambio frequenza sicuro</h2><p>Un cambio programmato attende la fine del TX o del QSO '
                           'FT in corso. Modifica soltanto frequenza e banda della radio e non avvia mai una '
                           "trasmissione. Se la CAT è disattivata o scollegata, l'evento viene segnalato senza "
                           'sintonizzare la radio.</p>\n'
                           '<p>Il programma si abilita separatamente per ciascun gruppo di modi. La scheda Modo mostra '
                           'se è attivo e se esiste un cambio in attesa.</p>'),
        'troubleshooting.html': ('Risoluzione dei problemi',
                                 '<h1>Risoluzione dei problemi</h1>\n'
                                 '<h2>Nessuna decodifica in ricezione</h2><p>Verifica che RX sia attivo, che '
                                 "l'ingresso audio sia quello corretto e che il livello superi il rumore senza "
                                 'saturare. Porta il marker del modo sul segnale. FT4/FT8 richiedono anche un orologio '
                                 'UTC preciso.</p>\n'
                                 '<h2>CAT o cambio banda non funzionano</h2><p>Controlla modello Hamlib, porta o '
                                 'indirizzo di rete ed esegui il test di lettura CAT. La scelta della banda FT '
                                 'sintonizza la frequenza standard soltanto quando la CAT è connessa.</p>\n'
                                 '<h2>Il TX non parte</h2><p>Configura nominativo e locator validi in Impostazioni → '
                                 'Utente/QTH. Controlla poi uscita audio TX, metodo PTT e instradamento dati della '
                                 'radio. Il Log runtime indica il motivo di un TX FT bloccato.</p>\n'
                                 '<h2>Il rotore non si muove</h2><p>Usa una connessione distinta dalla CAT radio, '
                                 'verifica i limiti meccanici e controlla le spie MOV/RDY. Non aggirare mai un limite '
                                 'o un arresto di emergenza segnalato.</p>'),
        'rotator.html': ('Rotore',
                         '<h1>Rotore</h1>\n'
                         '<p>Il controllo del rotore è indipendente dalla CAT radio. Rotore 1/2/3 hanno ciascuno '
                         'connessione Hamlib, geometria meccanica, limiti, posizione di parcheggio e bande assegnate '
                         'propri.</p>\n'
                         '<h2>Puntamento</h2><p>Inserisci locator Maidenhead, paese/DXCC o prefisso per calcolare '
                         'direzione e distanza dal tuo QTH. Puntamento manuale azimut/elevazione, inseguimento QSO e '
                         'inseguimento Luna/EME usano il profilo attivo.</p>\n'
                         '<h2>Geometria e calibrazione</h2><p>Scegli la scala azimutale reale: 360° con fermo a Nord o '
                         "Sud, sovrapposizione Yaesu a 450° oppure intervallo personalizzato. L'autocalibrazione "
                         "aggiorna la velocità misurata. La ricerca automatica del massimo resta entro l'apertura "
                         'AZ/EL impostata e si sospende durante il TX.</p>\n'
                         "<h2>Inseguimento del massimo del segnale</h2><p>Quando è attivo l'inseguimento QSO, una riga "
                         'di banda con <strong>Auto peak</strong> abilitato può rifinire il puntamento geometrico '
                         'usando il segnale realmente ricevuto. MadModem usa sonde discrete e limitate nel tempo, non '
                         'una scansione conica continua: al massimo 5 misure con rotore solo azimutale o 7 con Alt-Az, '
                         'con almeno 90 secondi fra due cicli. Pattern search è il default consigliato a bassa usura; '
                         'Golden section è disponibile solo per sistemi azimutali e Nelder-Mead solo per Alt-Az. Sono '
                         'necessari nominativo QSO e locator Maidenhead validi. La ricerca si arresta prima del TX '
                         'locale e torna al bersaglio QSO logico dopo il rilascio del PTT.</p>\n'
                         '<h2>Stato e sicurezza</h2><p>MOV indica movimento; RDY indica rotore connesso e fermo. La '
                         'sfera di navigazione mostra direzione attuale, bersaglio TG e sovrapposizione meccanica. '
                         'Prima dei movimenti automatici verifica limiti, avvolgimento dei cavi e arresto '
                         'accessibile.</p>\n'
                         '<h2>Controllo manuale e memorie</h2><p>Il funzionamento manuale è predefinito. Usa campi o '
                         'cursori di azimut/elevazione, controlla il bersaglio e premi Vai. Modifica direttamente nome '
                         'e angoli delle quattro memorie: non occorre muovere l’antenna per definirle. Richiama la '
                         'posizione salvata e premi Vai per muovere il rotore. Abilita esplicitamente l’inseguimento '
                         'QSO se vuoi il puntamento automatico; la direzione geometrica non coincide necessariamente '
                         'col segnale più forte. Scegli una velocità seriale standard uguale a quella del '
                         'controller.</p>'),
        'logbook_map.html': ('Registro QSO e mappa',
                             '<h1>Registro QSO e mappa</h1>\n'
                             '<p>Il registro ADIF raccoglie i collegamenti di tutti i modi che gestiscono QSO. Puoi '
                             'cercare e filtrare per nominativo, banda, modo, locator o intervallo UTC, quindi '
                             'esportare tutti i risultati o solo le righe selezionate.</p>\n'
                             '<p><strong>Invio QSO via UDP:</strong> in Impostazioni → Registro QSO abilita <em>Invia '
                             'i QSO registrati al server UDP</em> e imposta indirizzo e porta di destinazione '
                             '(predefiniti 127.0.0.1:2237). Dopo che un QSO è stato aggiunto con successo al registro '
                             'ADIF locale, MadModem invia un messaggio UDP Logged ADIF compatibile con WSJT-X/JTDX. Un '
                             'errore UDP non annulla mai il QSO salvato localmente.</p>\n'
                             '<p>La mappa QSO può mostrare sfondo online o locale, griglia Maidenhead, stazioni e '
                             'percorsi dal tuo QTH. Un unico pulsante Livelli sceglie gli elementi visibili. Il '
                             'locator selezionato può diventare anche il bersaglio del rotore.</p>\n'
                             '<h2>Esportare una selezione o un contest</h2><p>Apri il logbook con Ctrl+L o con Apri '
                             'logbook nel pannello FT. Filtra la tabella, seleziona le righe necessarie e usa Esporta '
                             'selezionati per un sottoinsieme ADIF; scegli filtrati/tutti solo se è ciò che desideri. '
                             'Per Cabrillo usa l’esportazione contest e scegli l’edizione per nome e date. La lista '
                             'deriva dai QSO riconosciuti nel log; le sessioni della stessa edizione vengono riunite. '
                             'Controlla l’anteprima, escludi righe indesiderate e risolvi scambi mancanti o '
                             'assegnazioni ambigue prima di salvare. Un record non riconosciuto richiede contest, '
                             'data, modo e scambi corretti: l’export non li inventa.</p>\n'
                             '<p>La sottolineatura riconosce il formato di un nominativo; i colori riflettono il '
                             'logbook locale, non una validazione QRZ. Seleziona un nominativo nel testo RX o nel '
                             'modulo QSO per mostrarlo nel pannello QRZ in basso a destra. Apri direttamente la pagina '
                             'QRZ oppure collega un account con accesso XML QRZ per i dettagli della stazione. Si '
                             'salva solo il nome utente: password e sessione restano in memoria fino alla chiusura di '
                             'MM. Le ricerche sono asincrone e memorizzate in cache per dieci minuti. I dati QRZ non '
                             'confermano la decodifica né la posizione operativa attuale e non sovrascrivono i campi '
                             'QSO né muovono il rotore.</p>'),
        'audio_cat_ptt.html': ('Audio, CAT e PTT',
                               '<h1>Audio, CAT e PTT</h1>\n'
                               '\n'
                               '<h2>Audio, PTT e CAT</h2><p>La tab Audio / PTT / CAT contiene ingressi/uscite audio, '
                               'metodo PTT, polling CAT, modello Hamlib e test sicuri. Il test CAT legge la frequenza '
                               'e non manda mai PTT. L’AGC software lato decoder è esposto solo dove è utile, per '
                               'esempio nelle impostazioni Modo CW sotto AFC.</p>\n'
                               '<h2>Operazione Split FT4/FT8</h2><p>Nelle impostazioni Radio/CAT sono disponibili '
                               '<b>Nessuna</b>, <b>Rig</b> e <b>Fake It</b>. Rig usa lo split nativo della radio '
                               'tramite Hamlib, che gestisce la mappatura fisica dei VFO/banchi; Fake It risintonizza '
                               'temporaneamente il VFO corrente prima della TX e lo ripristina dopo il PTT. Entrambe '
                               "richiedono il CAT e mantengono l'audio TX FT generato tra 1500 e 2000 Hz spostando la "
                               'sintonia a passi di 500 Hz.</p>\n'
                               '<h2>Porte e filtri radio</h2><p>Scegli marca e modello Hamlib reali, poi seleziona o '
                               'digita la porta seriale CAT e una velocità standard uguale a quella della radio. Il '
                               'PTT CAT usa questa connessione; la porta seriale PTT separata serve per RTS/DTR e non '
                               'è il numero del modello CAT. Evita di aprire indipendentemente la stessa porta per CAT '
                               'e PTT seriale. Prova prima la lettura CAT. Modo e larghezza filtro comunicati dalle '
                               'radio supportate informano il display, ma non restituiscono l’audio eliminato dal '
                               'filtro. TX audio AFSK e manipolazione hardware FSK/CW sono percorsi diversi: verifica '
                               'ingresso dati e instradamento della radio.</p>'),
        'radio_telescope.html': ('Radio Telescope',
                                 '<h1>Radio Telescope</h1><p>Radio Telescope è un modo in sola ricezione che crea una '
                                 'mappa della potenza relativa del rumore radio nel cielo Alt-Az visibile. Comanda il '
                                 'rotore configurato e memorizza una misura integrata per ogni cella esagonale '
                                 'dimensionata sul fascio d’antenna.</p>\n'
                                 '<h2>Prima della scansione</h2><ol><li>Configurare e collaudare il profilo del rotore '
                                 'Alt-Az, i limiti, la posizione di riposo e l’arresto di emergenza.</li><li>Inserire '
                                 'nel profilo rotore la larghezza del fascio d’antenna, usata per dimensionare le '
                                 'celle esagonali.</li><li>Scegliere frequenza audio inferiore e superiore, tempo di '
                                 'assestamento e tempo di integrazione.</li><li>Verificare ricevitore, ingresso audio '
                                 'e banda selezionata.</li></ol>\n'
                                 '<h2>Esecuzione della scansione</h2><p>Avvia scansione riporta prima l’antenna nella '
                                 'posizione iniziale richiesta, quando necessario. Il controllo punta il centro di '
                                 'ogni cella, attende l’assestamento meccanico, integra la banda audio selezionata e '
                                 'registra il risultato. Gestione degli estremi, inversione della direzione e ritorno '
                                 'alla posizione precedente dipendono dal profilo rotore e dalle impostazioni di '
                                 'scansione.</p>\n'
                                 '<h2>Mappa e dati</h2><p>La mappa usa esagoni adiacenti semitrasparenti sopra la '
                                 'griglia in gradi. Le misure vengono normalizzate in scala logaritmica per la '
                                 'colorazione. La lista campioni e l’export CSV permettono l’analisi numerica; '
                                 'Reimposta mappa cancella i dati della scansione corrente.</p>\n'
                                 '<h2>Sicurezza</h2><p>Il modo non trasmette, ma può muovere automaticamente un '
                                 'sistema d’antenna di grandi dimensioni. Non avviare la scansione prima di avere '
                                 'verificato limiti di azimut/elevazione, avvolgimento dei cavi, ostacoli e un metodo '
                                 'di arresto accessibile. Senza rotore collegato MadModem deve segnalare la '
                                 'condizione, non simulare una scansione fisica.</p>'),
        'ft8_ft4.html': ('FT4 / FT8',
                         '<h1>FT4 / FT8</h1>\n'
                         '<p>Seleziona una banda per sintonizzare via CAT la radio sulla frequenza FT standard. Il '
                         'verde indica RX e il rosso TX sulla waterfall; fai doppio clic su una decodifica per '
                         'scegliere il corrispondente e preparare la sequenza di messaggi.</p>\n'
                         '<h2>Temporizzazione del QSO</h2><p>Durante un QSO attivo, FT8 e FT4 decodificano prima un '
                         'gruppo limitato attorno alla frequenza audio del corrispondente. Una risposta con entrambi i '
                         'nominativi può così raggiungere il sequencer prima del resto della banda. Se il gruppo '
                         'mirato non trova la risposta, prosegue la normale decodifica a banda larga.</p>\n'
                         '<h2>Stato della sequenza</h2><p>L’orologio mostra il periodo corrente e il tempo alla '
                         'prossima TX. Il banner compatto distingue RX, messaggio in attesa dello slot, prossima TX '
                         'programmata e trasmissione in corso.</p>\n'
                         '<h2>Stazione e diagnostica</h2><p>Configura Nominativo e Locator validi in Impostazioni → '
                         'Utente/QTH prima di trasmettere. Usa Log runtime per la diagnostica di slot, decoder, CAT e '
                         'PTT. Analizza WAV decodifica una registrazione senza attivare PTT o scheduler TX.</p>\n'
                         "<h2>Operazione Split</h2><p>Con CAT abilitato, l'operazione Split mantiene il tono TX della "
                         "scheda audio nell'intervallo pulito 1500–2000 Hz conservando la frequenza RF scelta dal "
                         'marcatore TX rosso. Per esempio, un marcatore a 900 Hz diventa audio a 1900 Hz con '
                         'spostamento CAT di −1000 Hz; 2300 Hz diventa audio a 1800 Hz con spostamento di +500 Hz. '
                         '<b>Rig</b> usa lo split nativo della radio tramite Hamlib, che gestisce la mappatura fisica '
                         'dei VFO/banchi; <b>Fake It</b> risintonizza il VFO corrente a ogni transizione TX/RX. Se la '
                         'transazione CAT richiesta fallisce, la TX viene annullata senza fallback silenziosi.</p>\n'
                         '<h2>CQ e logbook</h2><p>Usa il selettore destinazione CQ per un CQ generale o diretto, per '
                         'esempio DX, USA o JA. Controlla il messaggio prima di abilitare TX. Apri logbook nel '
                         'pannello FT, oppure Ctrl+L, mostra i contatti registrati. Un messaggio in attesa non prova '
                         'che sia stato trasmesso audio: controlla stato TX e Log runtime se salta un periodo. Stop '
                         'annulla trasmissione e partenze in attesa.</p>'),
        'cw.html': ('CW / Morse',
                    '<h1>CW / Morse</h1>\n'
                    '<h2>Due ricevitori selezionati</h2><p>Il clic sinistro sul waterfall sceglie RX A verde; il clic '
                    'destro abilita o sintonizza RX B blu. Ogni ricevitore ha terminale, cancellazione, WPM '
                    'automatici/manuali, AFC e filtro indipendenti. Auto WPM acquisisce la velocità del segnale; i WPM '
                    'manuali servono quando la velocità è nota. Un filtro troppo stretto o fuori centro può eliminare '
                    'informazioni della manipolazione.</p>\n'
                    '<h2>Skimmer di banda</h2><p>Abilita <b>Skimmer</b> nel pannello CW e scegli accanto <b>Testo</b> '
                    'o <b>Solo CQ</b>. Vengono decodificate fino a 16 portanti indipendenti nella banda audio ricevuta '
                    'fra 100 e 3500 Hz, ciascuna con temporizzazione automatica e inseguimento della frequenza propri. '
                    'RX A/B restano disponibili.</p><p>Il testo scorre verticalmente accanto a ogni portante, con il '
                    'carattere più recente in basso. Le colonne evitano tracce e testi vicini. Se manca spazio, <b>+N '
                    '· zoom</b> indica le colonne nascoste: ingrandisci attorno ai segnali per separarle. La vista CQ '
                    'richiede due nominativi concordanti nel contesto di una chiamata CQ; una semplice risposta non è '
                    "un CQ. L'etichetta è un aiuto, non un QSO verificato nel log.</p>\n"
                    "<h2>Radio, TX e diagnostica</h2><p>Lo skimmer vede solo l'audio passato dalla radio. Un filtro CW "
                    'da 250 Hz non fornisce tutta la banda da 3 kHz: usa una banda RX più ampia per più segnali oppure '
                    'un filtro stretto per una stazione difficile. USB-D e CW possono avere filtri e instradamenti '
                    'audio diversi. Centra il segnale nel filtro effettivo prima di confrontare la '
                    'sensibilità.</p><p>I sei pulsanti macro usano le macro normali o il profilo contest CW attivo. '
                    'Durante il TX audio CW il carattere evidenziato segue la riproduzione. La diagnostica mostra il '
                    'ricevitore selezionato senza modificarne le decisioni. File → Avvia registrazione audio RX '
                    "(Ctrl+Maiusc+R) registra l'ingresso mono normalizzato per analisi successive. Rumore, fading e "
                    'segnali sovrapposti possono ancora causare errori o caratteri mancanti.</p>\n'
                    '<p>Lo skimmer di banda lavora in un thread separato con una coda audio limitata. La capacità si '
                    'adatta da 2 a 16 ricevitori per lasciare margine di elaborazione. Un sovraccarico scarta solo lo '
                    'storico dello skimmer, mai quello di RX A/B. Lo stato CW mostra il limite corrente di canali e il '
                    'conteggio dei sovraccarichi dello skimmer.</p>\n'
                    '<p>Apri Trasmissione CW nel pannello del modo CW. Scegli Tono audio tramite SSB/Data per il '
                    'metodo audio esistente, oppure KEY seriale (RTS/DTR) per un’interfaccia collegata all’ingresso '
                    'tasto CW. Seleziona porta COM e linea KEY effettive, imposta la radio in CW e abilita BK-IN se '
                    'non scegli una linea PTT. L’altra linea della stessa porta può fornire il PTT con anticipo/coda '
                    'configurabili; KEY e PTT devono usare linee diverse. Il KEY seriale non invia audio TX ed esclude '
                    'la forzatura CAT del modo CW audio, quindi non porta la radio in USB-D. WPM, testo e macro '
                    'contest sono condivisi col CW audio; il carattere evidenziato segue gli impulsi KEY. USB e '
                    'sistema operativo non garantiscono full QSK o precisione da manipolatore hardware.</p>\n'
                    '<p>Una porta KEY dedicata mantiene disponibile la CAT. Per condividere la porta CAT seriale, '
                    'imposta prima controllo di flusso CAT Nessuno ed entrambe le linee DTR e RTS forzate a OFF in '
                    'Audio/PTT/CAT. MM chiude la CAT per la durata del messaggio e la riconnette dopo la chiusura '
                    'della porta da parte del keyer. Stop interrompe l’attesa di un punto/linea e tenta il rilascio '
                    'KEY/PTT. Senza conferma del rilascio vengono bloccati ulteriori TX: ricollega l’interfaccia e '
                    'premi Stop per ritentare soltanto OFF. Un ritardo eccessivo interrompe il messaggio invece di '
                    'produrre raffiche di recupero. Verifica cablaggio e tempi sulla radio effettiva prima dell’uso in '
                    'contest.</p>'),
        'index.html': ('Guida MM',
                       '<h1>Guida MadModem</h1><p>MadModem riunisce modi digitali, audio/CAT/PTT, FT4/FT8, controllo '
                       'rotore, Radio Telescope, pianificatore, registro QSO e mappa in un’unica interfaccia '
                       "Qt.</p><ul><li><a href='quickstart.html'>Avvio rapido</a></li><li><a "
                       "href='audio_cat_ptt.html'>Audio, CAT e PTT</a></li><li><a href='waterfall.html'>Waterfall e "
                       "marker</a></li><li><a href='text_modes.html'>Modi testuali</a></li><li><a href='cw.html'>CW / "
                       "Morse</a></li><li><a href='ft8_ft4.html'>FT4 / FT8</a></li><li><a "
                       "href='rotator.html'>Rotore</a></li><li><a href='radio_telescope.html'>Radio "
                       "Telescope</a></li><li><a href='scheduler.html'>Pianificatore</a></li><li><a "
                       "href='logbook_map.html'>Registro QSO e mappa</a></li><li><a "
                       "href='troubleshooting.html'>Risoluzione problemi</a></li></ul>"),
        'quickstart.html': ('Avvio rapido',
                            '<h1>Avvio rapido</h1>\n<h2>Prima sessione</h2><ol><li>Installa il pacchetto adatto al sistema oppure estrai un archivio portabile. Su Linux portabile avvia AppRun.</li><li>Imposta nominativo e locator in Impostazioni → Utente/QTH.</li><li>In Audio / PTT / CAT scegli ingresso/uscita, modello radio reale e connessione. Prova la lettura CAT, poi controlla PTT e audio a potenza ridotta adeguata.</li><li>Scegli il modo e avvia RX. Regola il livello senza saturazione e sintonizza il marker. Per FT4/FT8 mantieni sincronizzato l’orologio UTC del PC.</li><li>Prepara e verifica il messaggio prima di abilitare TX. Stop annulla TX e partenze in attesa.</li><li>In CW o RTTY usa Skimmer per più segnali ricevuti, scegliendo Testo o CQ. Un filtro radio stretto limita la banda analizzata.</li><li>Apri il logbook con Ctrl+L. Filtra/seleziona contatti per ADIF; per Cabrillo scegli l’edizione contest e controlla l’anteprima QSO.</li><li>Ridimensiona le finestre dai bordi e dagli angoli. Prima di sostituire una copia portabile conserva settings.mad, log ADIF e registrazioni.</li></ol>\n<h2>Aggiornamenti</h2><p>All’avvio MM controlla le release stabili di l-papadopol/MM su GitHub. Il menu Aiuto offre un controllo manuale e l’opzione per disattivare il controllo iniziale. Bozze, prerelease e versioni uguali o precedenti vengono ignorate. Conferma il download e poi la chiusura di MM per applicarlo. Prima ferma TX e operazioni automatiche. Servono il pacchetto corretto e SHA256SUMS.txt. Le installazioni gestite aprono il proprio installer; restano le richieste di licenza e autorizzazione del sistema. Le copie portabili restano tali: viene conservato un backup completo accanto alla cartella del programma, impostazioni e logbook vengono preservati e MM riparte dopo una verifica della versione con tempo limite. Se la verifica fallisce, viene ripristinata la cartella precedente. Conserva il backup finché non hai provato l’aggiornamento. Windows conserva la variante CPU della copia portabile; gli installer la scelgono automaticamente. La selezione Linux automatica supporta solo Ubuntu 24.04 e Fedora 43. Dalla revisione sorgenti R4 sono accettati anche tag automatici come build-0.6.4-N: togli la spunta pre-release e attiva Latest su GitHub. Il tag può restare invariato. Serve una versione pubblica superiore a quella installata; un’altra build della stessa versione non attiva l’aggiornamento. I client precedenti richiedono un tag numerico o una prima installazione manuale.</p>')},
 'fr': {'waterfall.html': ('Waterfall et marqueurs',
                           '<h1>Waterfall et marqueurs</h1>\n'
                           '<p>Le waterfall affiche la bande audio utilisée par le mode choisi. Un clic gauche sur un '
                           'signal déplace le marqueur RX ; en FT4/FT8, un clic droit déplace le marqueur TX. Les '
                           'étiquettes FT et RTTY sur le spectre sont facultatives.</p>\n'
                           '<h2>Zoom et déplacement</h2><p>La molette zoome autour du pointeur. Maj+molette, une '
                           'molette horizontale ou le glisser avec le bouton central déplacent la plage visible. Un '
                           'double clic gauche rétablit toute la bande. Marqueurs et surimpressions restent liés à '
                           'leur fréquence audio réelle.</p>\n'
                           '<h2>Skimmers CW et RTTY</h2><p>Le panneau Mode correspondant commande texte et indicatifs '
                           'CQ. Le texte utilise des colonnes verticales distinctes, les CQ des étiquettes. Zoomez '
                           'pour séparer les signaux proches. Skimmer remplace la trace RTTY de la station '
                           'sélectionnée. Ces affichages ne lancent pas TX et n’enregistrent pas de QSO.</p>\n'
                           '<p>Faites glisser le séparateur horizontal au-dessus du waterfall pour modifier sa '
                           'hauteur. Une vue plus haute affiche davantage de caractères par colonne du skimmer ; la '
                           'hauteur est mémorisée. L’échelle complète 100–3000 Hz utilise les repères 100, 400, 700, '
                           '1000, 1400, 1800, 2200, 2600 et 3000 Hz. Les vues agrandies utilisent des fréquences '
                           'arrondies à leur position réelle.</p>'),
        'text_modes.html': ('Modes texte',
                            '<h1>Modes texte</h1>\n'
                            '<h2>RTTY : station sélectionnée</h2><p>Choisissez le préréglage débit/décalage et la '
                            'polarité normale ou inversée, puis placez Mark/Space sur le signal. Terminal, AFC, macros '
                            'et fiche concours concernent cette paire. Réservez le préréglage personnalisé aux '
                            'paramètres différents. La trace textuelle de la station sélectionnée est '
                            'facultative.</p><h2>Skimmer RTTY de bande</h2><p>Activez <b>Skimmer</b>, puis '
                            '<b>Texte</b> ou <b>CQ uniquement</b>. <b>Canaux</b> limite les récepteurs simultanés à '
                            '2–16 (12 par défaut). Chaque paire possède son propre état lettres/chiffres Baudot et son '
                            'propre rythme. Toutes utilisent le débit, le décalage et la polarité choisis : les '
                            'formats RTTY mélangés ne sont pas reconnus automatiquement.</p><p>Le balayage couvre '
                            "l'audio reçu de 100 à 3500 Hz et suit la fréquence de chaque paire sans modifier le "
                            'décalage. Le texte défile verticalement ; la vue CQ exige deux indicatifs identiques dans '
                            'un contexte CQ. Les textes et traces Mark/Space voisins restent dégagés. <b>+N · zoom</b> '
                            'signale des colonnes manquant de place. Filtres, paires superposées, QRM et erreurs de '
                            'décodage limitent les résultats. Élargissez le filtre radio pour plusieurs '
                            "stations.</p><p>Le skimmer ne choisit pas le correspondant, ne remplit ni n'enregistre de "
                            'QSO, ne déplace pas le rotateur et ne lance pas TX. Cliquez sur la paire souhaitée et '
                            'vérifiez le terminal avant la macro de réponse. Effacer RX, changer de fréquence ou de '
                            "format, ou perdre de l'audio réinitialise le suivi concerné. Le texte skimmer est effacé "
                            'après TX local. Désactiver Skimmer rétablit la trace facultative de la station '
                            'sélectionnée.</p><h2>Macros et concours</h2><p>Les macros du waterfall fonctionnent aussi '
                            "hors concours. En concours, choisissez l'épreuve et vérifiez votre échange avant la "
                            "réponse. Contrôlez le correspondant et l'échange reçu avant l'enregistrement.</p><h2>PSK, "
                            'MFSK et Feld Hell</h2><p>Choisissez le mode, placez son marqueur et démarrez RX. Débit, '
                            'filtre et AFC dépendent du mode. Les macros utilisent votre identité dans les '
                            'paramètres.</p>'),
        'scheduler.html': ('Planificateur',
                           '<h1>Planificateur</h1>\n'
                           '<p>Le planificateur applique par CAT un programme UTC quotidien de changements de bande et '
                           "de fréquence. Chaque ligne indique l'heure, le groupe de modes et la fréquence ; une "
                           'entrée FT4/FT8 peut utiliser la fréquence standard de la bande choisie.</p>\n'
                           "<h2>Changement sûr</h2><p>Un changement programmé attend la fin d'une TX ou d'un QSO FT "
                           "actif. Il ne modifie que la fréquence/bande de la radio et ne lance jamais d'émission. Si "
                           "la CAT est désactivée ou déconnectée, l'événement est signalé sans accorder la radio.</p>\n"
                           "<p>Activez le programme séparément pour chaque groupe de modes. L'onglet Mode indique son "
                           'état et tout changement en attente.</p>'),
        'troubleshooting.html': ('Dépannage',
                                 '<h1>Dépannage</h1>\n'
                                 '<h2>Aucun décodage en réception</h2><p>Vérifiez que RX est actif, que la bonne '
                                 'entrée audio est choisie et que le niveau dépasse le bruit sans saturer. Placez le '
                                 'marqueur du mode sur le signal. FT4/FT8 exigent aussi une horloge UTC précise.</p>\n'
                                 '<h2>CAT ou changement de bande inactif</h2><p>Contrôlez le modèle Hamlib, le port ou '
                                 "l'adresse réseau, puis lancez le test de lecture CAT. Le choix d'une bande FT "
                                 'accorde la fréquence standard uniquement lorsque la CAT est connectée.</p>\n'
                                 '<h2>La TX ne démarre pas</h2><p>Renseignez un indicatif et un locator valides dans '
                                 'Réglages → Utilisateur/QTH. Vérifiez ensuite la sortie audio TX, la méthode PTT et '
                                 "le routage du mode données de la radio. Le journal d'exécution indique pourquoi une "
                                 'TX FT est bloquée.</p>\n'
                                 '<h2>Le rotateur ne bouge pas</h2><p>Utilisez une connexion distincte de la CAT '
                                 'radio, contrôlez les limites mécaniques et les voyants MOV/RDY. Ne contournez jamais '
                                 "une limite ou un arrêt d'urgence signalé.</p>"),
        'rotator.html': ('Rotateur',
                         '<h1>Rotateur</h1>\n'
                         '<p>La commande du rotateur est indépendante de la CAT radio. Rotateur 1/2/3 possèdent chacun '
                         'leur connexion Hamlib, géométrie mécanique, limites, position de parc et affectations de '
                         'bandes.</p>\n'
                         '<h2>Pointage</h2><p>Saisissez un locator Maidenhead, un pays/DXCC ou un préfixe pour '
                         "calculer l'azimut et la distance depuis votre QTH. Le pointage manuel azimut/élévation, le "
                         'suivi QSO et le suivi Lune/EME utilisent le profil actif.</p>\n'
                         "<h2>Géométrie et étalonnage</h2><p>Choisissez l'échelle réelle : butée Nord ou Sud à 360°, "
                         "recouvrement Yaesu à 450° ou plage personnalisée. L'étalonnage automatique actualise la "
                         'vitesse mesurée. La recherche automatique du maximum reste dans la plage AZ/EL fixée et '
                         "s'interrompt pendant la TX.</p>\n"
                         '<h2>Suivi du maximum du signal</h2><p>Lorsque le suivi QSO est actif, une ligne de bande '
                         'avec <strong>Auto peak</strong> activé peut affiner le pointage géométrique à partir du '
                         'signal réellement reçu. MadModem utilise des sondes discrètes et limitées, et non un '
                         'balayage conique continu : au maximum 5 mesures avec un rotor azimutal seul ou 7 en Alt-Az, '
                         'avec au moins 90 secondes entre deux cycles. Pattern search est le choix recommandé à faible '
                         'usure ; Golden section est réservé aux systèmes azimutaux et Nelder-Mead aux systèmes '
                         "Alt-Az. Un indicatif QSO et un locator Maidenhead valides sont requis. La recherche s'arrête "
                         'avant la TX locale et revient à la cible QSO logique après relâchement du PTT.</p>\n'
                         "<h2>État et sécurité</h2><p>MOV indique un mouvement ; RDY indique une connexion à l'arrêt. "
                         'La sphère de navigation montre le pointage, la cible TG et le recouvrement mécanique. '
                         'Vérifiez limites, torsion des câbles et arrêt accessible avant tout mouvement '
                         'automatique.</p>\n'
                         '<h2>Commande manuelle et mémoires</h2><p>Le mode manuel est la valeur initiale. Utilisez '
                         'champs ou curseurs d’azimut/élévation, vérifiez la cible et appuyez sur Aller. Modifiez '
                         'directement les noms et angles des quatre mémoires sans déplacer l’antenne. Rappelez la '
                         'position puis appuyez sur Aller pour déplacer le rotateur. Activez explicitement le suivi '
                         'QSO pour le pointage automatique ; la direction géométrique ne donne pas toujours le signal '
                         'maximal. Choisissez un débit série standard correspondant au contrôleur.</p>'),
        'logbook_map.html': ('Journal et carte',
                             '<h1>Journal et carte</h1>\n'
                             '<p>Le journal ADIF regroupe les contacts de tous les modes avec QSO. Recherchez et '
                             'filtrez par indicatif, bande, mode, locator ou intervalle UTC, puis exportez tous les '
                             'résultats ou seulement les lignes choisies.</p>\n'
                             '<p><strong>Envoi des QSO par UDP :</strong> dans Réglages → Journal, activez l’envoi '
                             'vers le serveur UDP et indiquez l’adresse et le port de destination (127.0.0.1:2237 par '
                             'défaut). Après l’ajout réussi du QSO au journal ADIF local, MadModem envoie un message '
                             'UDP ADIF journalisé compatible WSJT-X/JTDX. Un échec UDP n’annule jamais l’entrée '
                             'locale.</p>\n'
                             '<p>La carte QSO peut afficher un fond en ligne ou local, la grille Maidenhead, les '
                             'stations et les trajets depuis votre QTH. Un seul bouton Calques choisit les éléments '
                             'visibles. Le locator sélectionné peut aussi devenir la cible du rotateur.</p>\n'
                             '<h2>Exporter une sélection ou un concours</h2><p>Ouvrez le journal avec Ctrl+L ou depuis '
                             'le panneau FT. Filtrez, sélectionnez les lignes voulues et utilisez Exporter la '
                             'sélection pour un sous-ensemble ADIF ; choisissez filtrés/tous uniquement si nécessaire. '
                             'Pour Cabrillo, choisissez l’export de concours et l’édition par nom et dates. La liste '
                             'provient des QSO reconnus ; les sessions d’une même édition sont réunies. Vérifiez '
                             'l’aperçu, excluez les lignes inutiles et corrigez les échanges manquants ou les '
                             'affectations ambiguës avant de sauvegarder. Les données concours, date, mode et échange '
                             'doivent être correctes : l’export ne les invente pas.</p>\n'
                             '<p>Le soulignement reconnaît le format d’un indicatif ; les couleurs reflètent le '
                             'journal local, pas une validation QRZ. Sélectionnez un indicatif dans le texte RX ou le '
                             'formulaire QSO pour l’afficher dans le panneau QRZ en bas à droite. Ouvrez sa page QRZ '
                             'ou connectez un compte avec accès XML QRZ pour les détails. Seul le nom d’utilisateur '
                             'est enregistré : le mot de passe et la session restent en mémoire jusqu’à la fermeture '
                             'de MM. Les recherches sont asynchrones et mises en cache dix minutes. Les données QRZ ne '
                             'confirment ni le décodage ni la position actuelle et ne modifient jamais le QSO ou le '
                             'rotateur.</p>'),
        'audio_cat_ptt.html': ('Audio, CAT et PTT',
                               '<h1>Audio, CAT et PTT</h1>\n'
                               '\n'
                               '<h2>Audio, CAT et PTT</h2><p>L’onglet Audio / PTT / CAT contient les périphériques '
                               'audio, la méthode PTT, le polling CAT, le modèle Hamlib et les tests sûrs. Le test CAT '
                               'lit la fréquence et n’active jamais le PTT.</p>\n'
                               '<h2>Fonctionnement Split FT4/FT8</h2><p>Les réglages Radio/CAT proposent <b>Aucun</b>, '
                               '<b>Rig</b> et <b>Fake It</b>. Rig utilise le split natif du transceiver via Hamlib, '
                               'qui gère le mappage physique des VFO/banques ; Fake It réaccorde temporairement le VFO '
                               "courant avant l'émission puis le restaure après le PTT. Les deux nécessitent le CAT et "
                               "maintiennent l'audio TX FT entre 1500 et 2000 Hz en déplaçant l'accord par pas de 500 "
                               'Hz.</p>\n'
                               '<h2>Ports et filtres radio</h2><p>Choisissez le fabricant et le modèle Hamlib réels, '
                               'puis sélectionnez ou saisissez le port CAT et un débit série standard identique à '
                               'celui de la radio. PTT CAT utilise cette connexion ; le port PTT séparé sert à '
                               'RTS/DTR, pas au numéro du modèle CAT. Évitez deux ouvertures indépendantes du même '
                               'port. Testez la lecture CAT avant TX. Le mode et la largeur rapportés par les radios '
                               'compatibles renseignent l’affichage sans restituer l’audio filtré. TX audio AFSK et '
                               'manipulation matérielle FSK/CW sont différents : vérifiez l’entrée de données et le '
                               'routage radio.</p>'),
        'radio_telescope.html': ('Radiotélescope',
                                 '<h1>Radiotélescope</h1><p>Le mode Radiotélescope fonctionne uniquement en réception '
                                 'et cartographie la puissance relative du bruit radio dans le ciel Alt-Az visible. Il '
                                 'commande le rotateur configuré et mémorise une mesure intégrée pour chaque cellule '
                                 'hexagonale dimensionnée selon le faisceau de l’antenne.</p>\n'
                                 '<h2>Avant le balayage</h2><ol><li>Configurer et tester le profil du rotateur Alt-Az, '
                                 'les limites, la position de repos et l’arrêt d’urgence.</li><li>Saisir la largeur du '
                                 'faisceau de l’antenne dans le profil du rotateur; elle détermine la taille des '
                                 'cellules.</li><li>Choisir les fréquences audio basse et haute, le temps de '
                                 'stabilisation et le temps d’intégration.</li><li>Vérifier le récepteur, l’entrée '
                                 'audio et la bande sélectionnée.</li></ol>\n'
                                 '<h2>Exécution du balayage</h2><p>Démarrer le balayage ramène d’abord l’antenne à la '
                                 'position initiale requise si nécessaire. Le contrôleur vise le centre de chaque '
                                 'cellule, attend la stabilisation mécanique, intègre la bande audio choisie et '
                                 'enregistre le résultat. Les fins de course, l’inversion du sens et le retour à la '
                                 'position antérieure dépendent du profil du rotateur et des réglages du '
                                 'balayage.</p>\n'
                                 '<h2>Carte et données</h2><p>La carte utilise des hexagones adjacents '
                                 'semi-transparents sur la grille graduée. Les mesures sont normalisées sur une '
                                 'échelle logarithmique pour la coloration. La liste des échantillons et l’export CSV '
                                 'servent à l’analyse numérique; Réinitialiser la carte efface les données '
                                 'courantes.</p>\n'
                                 '<h2>Sécurité</h2><p>Le mode n’émet pas, mais il peut déplacer automatiquement une '
                                 'grande antenne. Ne démarrez jamais un balayage avant d’avoir vérifié les limites '
                                 'azimut/élévation, l’enroulement des câbles, les obstacles et un moyen d’arrêt '
                                 'accessible. Sans rotateur connecté, MadModem doit signaler l’état au lieu de simuler '
                                 'un balayage physique.</p>'),
        'ft8_ft4.html': ('FT4 / FT8',
                         '<h1>FT4 / FT8</h1>\n'
                         '<p>Sélectionnez une bande pour régler par CAT la radio sur la fréquence FT standard. Le vert '
                         'indique RX et le rouge TX sur la waterfall ; double-cliquez sur un décodage pour choisir le '
                         'correspondant et préparer la séquence.</p>\n'
                         '<h2>Temporisation du QSO</h2><p>Pendant un QSO actif, FT8 et FT4 décodent d’abord un groupe '
                         'limité autour de la fréquence audio du correspondant. Une réponse contenant les deux '
                         'indicatifs peut ainsi atteindre le séquenceur avant la fin du reste de la bande. En cas '
                         'd’échec, le décodage large bande normal continue.</p>\n'
                         '<h2>État de la séquence</h2><p>L’horloge affiche la période courante et le temps avant la '
                         'prochaine TX. La bannière compacte distingue RX, un message en attente de créneau, la '
                         'prochaine TX programmée et l’émission en cours.</p>\n'
                         '<h2>Station et diagnostics</h2><p>Configurez un indicatif et un locator valides dans '
                         'Réglages → Utilisateur/QTH avant d’émettre. Utilisez le journal d’exécution pour les '
                         'diagnostics de créneau, décodeur, CAT et PTT. Analyser WAV décode un enregistrement sans '
                         'armer le PTT ni le planificateur TX.</p>\n'
                         '<h2>Fonctionnement Split</h2><p>Avec le CAT activé, le Split maintient la tonalité TX de la '
                         'carte son dans la plage propre de 1500 à 2000 Hz tout en conservant la fréquence RF choisie '
                         'par le marqueur TX rouge. Par exemple, un marqueur à 900 Hz devient un audio à 1900 Hz avec '
                         'un décalage CAT de −1000 Hz ; 2300 Hz devient 1800 Hz avec +500 Hz. <b>Rig</b> utilise le '
                         'split natif du transceiver via Hamlib, qui gère le mappage physique des VFO/banques ; '
                         '<b>Fake It</b> réaccorde le VFO courant à chaque transition TX/RX. Si la transaction CAT '
                         "échoue, l'émission est annulée sans repli silencieux.</p>\n"
                         '<h2>CQ et journal</h2><p>Le sélecteur de destination CQ prépare un appel général ou dirigé, '
                         'par exemple DX, USA ou JA. Contrôlez le message avant TX. Ouvrir le journal dans le panneau '
                         'FT, ou Ctrl+L, affiche les contacts enregistrés. Un message en attente ne prouve pas une '
                         'émission audio : consultez l’état TX et le journal d’exécution en cas de période manquée. '
                         'Stop annule TX et les départs en attente.</p>'),
        'cw.html': ('CW / Morse',
                    '<h1>CW / Morse</h1>\n'
                    '<h2>Deux récepteurs sélectionnés</h2><p>Le clic gauche sur le waterfall sélectionne RX A vert ; '
                    'le clic droit active ou règle RX B bleu. Chacun dispose de son terminal, effacement, WPM '
                    'automatique/manuel, AFC et filtre. Auto WPM acquiert la vitesse ; le réglage manuel convient si '
                    'elle est connue. Un filtre trop étroit ou décentré peut supprimer des informations de '
                    'manipulation.</p>\n'
                    '<h2>Skimmer de bande</h2><p>Activez <b>Skimmer</b> dans le panneau CW puis choisissez '
                    "<b>Texte</b> ou <b>CQ uniquement</b>. Jusqu'à 16 porteuses indépendantes sont décodées entre 100 "
                    "et 3500 Hz dans l'audio reçu, chacune avec son propre suivi de fréquence et de rythme. RX A/B "
                    'restent disponibles.</p><p>Le texte défile verticalement près de chaque porteuse, le dernier '
                    'caractère en bas. Les colonnes évitent les traces et textes voisins. <b>+N · zoom</b> indique les '
                    'colonnes masquées faute de place : zoomez sur les signaux. La vue CQ exige deux indicatifs '
                    'identiques dans un contexte CQ ; une réponse seule ne suffit pas. Une étiquette ne constitue pas '
                    'un QSO vérifié.</p>\n'
                    "<h2>Radio, TX et diagnostic</h2><p>Le skimmer ne reçoit que l'audio transmis par le filtre radio. "
                    'Un filtre CW de 250 Hz ne fournit pas toute une bande de 3 kHz : élargissez la réception pour '
                    'plusieurs signaux ou utilisez un filtre étroit pour une station difficile. USB-D et CW peuvent '
                    'avoir des filtres et routages différents. Centrez le signal dans le filtre réel avant de comparer '
                    'la sensibilité.</p><p>Les six macros utilisent les textes normaux ou le profil de concours CW '
                    'actif. En TX audio CW, le caractère surligné suit la lecture. Le diagnostic observe le récepteur '
                    "sélectionné sans modifier ses décisions. Fichier → Démarrer l'enregistrement audio RX "
                    "(Ctrl+Maj+R) enregistre l'entrée mono normalisée. Bruit, fading et signaux superposés peuvent "
                    'encore produire des erreurs.</p>\n'
                    '<p>Le skimmer de bande utilise un thread séparé et une file audio limitée. Sa capacité varie de 2 '
                    'à 16 récepteurs pour conserver une marge de calcul. Une surcharge efface uniquement l’historique '
                    'du skimmer, jamais celui de RX A/B. L’état CW indique la limite de canaux et le nombre de '
                    'surcharges du skimmer.</p>\n'
                    '<p>Ouvrez Transmission CW dans le panneau du mode CW. Choisissez Tonalité audio via SSB/Data pour '
                    'la méthode audio existante, ou KEY série (RTS/DTR) pour une interface raccordée à l’entrée clé '
                    'CW. Sélectionnez le port COM et la ligne KEY réels, réglez la radio en CW et activez BK-IN sans '
                    'ligne PTT. L’autre ligne du même port peut fournir le PTT avec avance/maintien réglables ; KEY et '
                    'PTT doivent être distincts. KEY série n’envoie pas d’audio TX et ignore le changement de mode CAT '
                    'du CW audio : la radio reste hors USB-D. Vitesse, texte et macros contest sont partagés avec le '
                    'CW audio ; la surbrillance suit les impulsions KEY. USB et le système ne garantissent pas le QSK '
                    'intégral ou la précision d’un manipulateur matériel.</p>\n'
                    '<p>Un port KEY dédié maintient la CAT disponible. Pour partager le port CAT série, désactivez le '
                    'contrôle de flux CAT et forcez DTR et RTS sur OFF dans Audio/PTT/CAT. MM ferme la CAT pendant le '
                    'message et la reconnecte après fermeture du port par le manipulateur. Stop interrompt l’attente '
                    'd’un point/trait et tente de libérer KEY/PTT. Sans confirmation, les TX suivants sont bloqués : '
                    'rebranchez l’interface et appuyez sur Stop pour réessayer uniquement OFF. Un retard excessif '
                    'arrête le message au lieu de produire une rafale de rattrapage. Vérifiez câblage et temporisation '
                    'sur la radio avant un contest.</p>'),
        'index.html': ('Aide MM',
                       '<h1>Aide MadModem</h1><p>MadModem réunit les modes numériques, audio/CAT/PTT, FT4/FT8, la '
                       'commande du rotateur, le radiotélescope, le planificateur, le journal et la carte QSO dans une '
                       "seule interface Qt.</p><ul><li><a href='quickstart.html'>Démarrage rapide</a></li><li><a "
                       "href='audio_cat_ptt.html'>Audio, CAT et PTT</a></li><li><a href='waterfall.html'>Waterfall et "
                       "marqueurs</a></li><li><a href='text_modes.html'>Modes texte</a></li><li><a href='cw.html'>CW / "
                       "Morse</a></li><li><a href='ft8_ft4.html'>FT4 / FT8</a></li><li><a "
                       "href='rotator.html'>Rotateur</a></li><li><a "
                       "href='radio_telescope.html'>Radiotélescope</a></li><li><a "
                       "href='scheduler.html'>Planificateur</a></li><li><a href='logbook_map.html'>Journal et "
                       "carte</a></li><li><a href='troubleshooting.html'>Dépannage</a></li></ul>"),
        'quickstart.html': ('Démarrage rapide',
                            '<h1>Démarrage rapide</h1>\n<h2>Première session</h2><ol><li>Installez le paquet adapté au système ou extrayez une archive portable. Sous Linux portable, lancez AppRun.</li><li>Réglez indicatif et locator dans Paramètres → Utilisateur/QTH.</li><li>Dans Audio / PTT / CAT, choisissez entrée/sortie, modèle réel et connexion. Testez la lecture CAT, puis PTT et audio à puissance réduite adaptée.</li><li>Choisissez le mode et démarrez RX. Évitez la saturation et placez le marqueur. Synchronisez l’horloge UTC pour FT4/FT8.</li><li>Préparez et vérifiez le message avant TX. Stop annule TX et les départs en attente.</li><li>En CW ou RTTY, Skimmer surveille plusieurs signaux avec Texte ou CQ. Un filtre radio étroit limite la bande analysée.</li><li>Ctrl+L ouvre le journal. Filtrez/sélectionnez pour ADIF ; pour Cabrillo choisissez l’édition du concours et vérifiez l’aperçu QSO.</li><li>Redimensionnez les fenêtres par les bords et coins. Avant de remplacer une copie portable, conservez settings.mad, journaux ADIF et enregistrements.</li></ol>\n<h2>Mises à jour</h2><p>Au démarrage, MM recherche les versions stables de l-papadopol/MM sur GitHub. Le menu Aide permet une vérification manuelle et la désactivation de la recherche initiale. Les brouillons, préversions et versions identiques ou antérieures sont ignorés. Confirmez le téléchargement, puis la fermeture de MM pour l’appliquer. Arrêtez d’abord TX et le fonctionnement automatique. Le paquet adapté et SHA256SUMS.txt sont requis. Une installation gérée ouvre son installateur natif, avec les demandes de licence et d’autorisation du système. Une copie portable reste portable : une sauvegarde complète est conservée à côté du dossier du programme, les réglages et journaux sont préservés et MM redémarre après un contrôle de version limité dans le temps. Si ce contrôle échoue, le dossier précédent est restauré. Gardez la sauvegarde jusqu’à validation de la mise à jour. Windows conserve la variante CPU portable ; l’installateur choisit automatiquement. La sélection Linux automatique couvre uniquement Ubuntu 24.04 et Fedora 43. Depuis la révision source R4, les tags automatiques comme build-0.6.4-N sont aussi acceptés : désactivez pre-release et activez Latest sur GitHub. Le tag peut rester inchangé. Une version publique supérieure est requise ; une autre compilation de la même version ne déclenche pas de mise à jour. Les anciens clients nécessitent un tag numérique ou une première installation manuelle.</p>')},
 'de': {'waterfall.html': ('Wasserfall und Marker',
                           '<h1>Wasserfall und Marker</h1>\n'
                           '<p>Der Wasserfall zeigt den vom gewählten Modus verwendeten Audiobereich. Ein Linksklick '
                           'auf ein Signal setzt den RX-Marker; bei FT4/FT8 setzt ein Rechtsklick den TX-Marker. FT- '
                           'und RTTY-Hinweise im Spektrum sind optional.</p>\n'
                           '<h2>Zoom und Verschieben</h2><p>Das Mausrad zoomt um den Zeiger. Umschalt+Rad, ein '
                           'horizontales Rad oder Ziehen mit der mittleren Taste verschieben den Ausschnitt. Ein '
                           'linker Doppelklick stellt den gesamten Bereich wieder her. Marker und Einblendungen '
                           'bleiben an ihre tatsächliche Audiofrequenz gebunden.</p>\n'
                           '<h2>CW- und RTTY-Skimmer</h2><p>Text und CQ-Rufzeichen werden im jeweiligen Modusfeld '
                           'gesteuert. Text nutzt getrennte senkrechte Spalten, CQ verwendet Beschriftungen. Bei '
                           'dichten Signalen vergrößern. Skimmer ersetzt die RTTY-Textspur der ausgewählten Station. '
                           'Diese Anzeigen starten kein TX und schreiben kein QSO.</p>\n'
                           '<p>Den horizontalen Trenner über dem Wasserfall ziehen, um dessen Höhe zu ändern. Höhere '
                           'Ansichten zeigen mehr Zeichen pro Skimmerspalte; die Höhe wird gespeichert. Die '
                           'vollständige Skala von 100–3000 Hz zeigt 100, 400, 700, 1000, 1400, 1800, 2200, 2600 und '
                           '3000 Hz. Vergrößerte Ansichten zeigen gerundete Frequenzen an ihren tatsächlichen '
                           'Positionen.</p>'),
        'text_modes.html': ('Textmodi',
                            '<h1>Textmodi</h1>\n'
                            '<h2>RTTY: ausgewählte Station</h2><p>Wählen Sie Baud/Shift-Vorgabe und normale oder '
                            'umgekehrte Polarität; setzen Sie Mark/Space auf das Signal. Terminal, AFC, Makros und '
                            'Contestformular gehören zu diesem Paar. Verwenden Sie eigene Vorgaben nur für abweichende '
                            'Parameter. Die Textspur der ausgewählten Station ist '
                            'optional.</p><h2>RTTY-Bandskimmer</h2><p>Aktivieren Sie <b>Skimmer</b> und daneben '
                            '<b>Text</b> oder <b>Nur CQ-Rufzeichen</b>. <b>Kanäle</b> begrenzt gleichzeitige Empfänger '
                            'auf 2–16, voreingestellt sind 12. Jedes Paar hat eigene '
                            'Baudot-Buchstaben/Ziffern-Umschaltung und Zeichentaktung. Alle nutzen die gewählte '
                            'Baudrate, Shift und Polarität; gemischte RTTY-Formate werden nicht automatisch '
                            'erkannt.</p><p>Die Suche umfasst empfangenes Audio von 100 bis 3500 Hz und verfolgt Paare '
                            'bei unveränderter Shift. Text läuft senkrecht; CQ verlangt zwei gleiche Rufzeichen im '
                            'CQ-Kontext. Benachbarte Texte und Mark/Space-Spuren bleiben frei. <b>+N · zoom</b> weist '
                            'auf Platzmangel hin. Funkgerätefilter, überlagerte Paare, QRM und Dekodierfehler '
                            'begrenzen das Ergebnis. Für mehrere Stationen ist ein breiteres Funkgerätefilter '
                            'erforderlich.</p><p>Der Skimmer wählt keinen Partner, trägt kein QSO ein, bewegt keinen '
                            'Rotor und startet kein TX. Klicken Sie auf das gewünschte Paar und prüfen Sie das '
                            'Terminal vor dem Antwortmakro. RX löschen, Frequenz- oder Formatwechsel und Audiolücken '
                            'setzen die betroffene Verfolgung zurück. Nach lokalem TX wird Skimmertext gelöscht. '
                            'Ausschalten gibt die optionale Textspur der ausgewählten Station frei.</p><h2>Makros und '
                            'Contest</h2><p>Die Wasserfallmakros funktionieren auch außerhalb von Contests. Im Contest '
                            'wählen Sie den Wettbewerb und prüfen den eigenen Austausch vor der Antwort. Prüfen Sie '
                            'Partner und empfangenen Austausch vor dem Loggen.</p><h2>PSK, MFSK und Feld '
                            'Hell</h2><p>Modus wählen, Marker abstimmen und RX starten. Baudrate, Filter und AFC '
                            'hängen vom Modus ab. Makros verwenden Ihre Stationsdaten aus den Einstellungen.</p>'),
        'scheduler.html': ('Planer',
                           '<h1>Planer</h1>\n'
                           '<p>Der Planer setzt über CAT einen täglichen UTC-Plan für Band- und Frequenzwechsel um. '
                           'Jede Zeile enthält Uhrzeit, Modusgruppe und Frequenz; FT4/FT8-Einträge können die '
                           'Standardfrequenz des gewählten Bandes verwenden.</p>\n'
                           '<h2>Sicherer Frequenzwechsel</h2><p>Ein geplanter Wechsel wartet, solange TX oder ein '
                           'FT-QSO aktiv ist. Er ändert nur Funkfrequenz und Band und startet niemals eine Sendung. '
                           'Ist CAT aus oder getrennt, wird das Ereignis gemeldet, ohne das Funkgerät '
                           'abzustimmen.</p>\n'
                           '<p>Der Plan wird für jede unterstützte Modusgruppe einzeln aktiviert. Der Reiter Modus '
                           'zeigt Aktivierung und anstehende Wechsel.</p>'),
        'troubleshooting.html': ('Fehlersuche',
                                 '<h1>Fehlersuche</h1>\n'
                                 '<h2>Keine Empfangsdekodierung</h2><p>Prüfen Sie, ob RX läuft, der richtige '
                                 'Audioeingang gewählt ist und der Pegel über dem Rauschen liegt, ohne zu übersteuern. '
                                 'Setzen Sie den Modusmarker auf das Signal. FT4/FT8 benötigen zusätzlich eine genaue '
                                 'UTC-Uhr.</p>\n'
                                 '<h2>CAT- oder Bandwechsel funktioniert nicht</h2><p>Prüfen Sie Hamlib-Modell, Port '
                                 'oder Netzwerkadresse mit dem CAT-Lesetest. Die FT-Bandwahl stimmt nur bei '
                                 'bestehender CAT-Verbindung auf die Standardfrequenz ab.</p>\n'
                                 '<h2>TX startet nicht</h2><p>Tragen Sie unter Einstellungen → Benutzer/QTH ein '
                                 'gültiges Rufzeichen und einen Locator ein. Prüfen Sie danach TX-Audioausgang, '
                                 'PTT-Verfahren und Datenmodus-Routing des Funkgeräts. Das Laufzeitprotokoll nennt den '
                                 'Grund für eine blockierte FT-Sendung.</p>\n'
                                 '<h2>Rotor bewegt sich nicht</h2><p>Verwenden Sie eine von der Funkgeräte-CAT '
                                 'getrennte Verbindung, prüfen Sie die mechanischen Grenzen und die Anzeigen MOV/RDY. '
                                 'Gemeldete Grenzen oder Not-Aus niemals umgehen.</p>'),
        'rotator.html': ('Rotor',
                         '<h1>Rotor</h1>\n'
                         '<p>Die Rotorsteuerung ist von der Funkgeräte-CAT unabhängig. Rotor 1/2/3 besitzen jeweils '
                         'eine eigene Hamlib-Verbindung, Mechanik, Grenzwerte, Parkposition und Bandzuordnung.</p>\n'
                         '<h2>Ausrichten</h2><p>Maidenhead-Locator, Land/DXCC oder Präfix eingeben, um Peilung und '
                         'Entfernung vom eigenen QTH zu berechnen. Manuelle Azimut-/Elevationsvorgabe, QSO-Nachführung '
                         'und Mond-/EME-Nachführung verwenden das aktive Profil.</p>\n'
                         '<h2>Geometrie und Kalibrierung</h2><p>Wählen Sie die reale Skala: 360° Nord- oder '
                         'Südanschlag, Yaesu-Überlappung mit 450° oder eigener Bereich. Die automatische Kalibrierung '
                         'aktualisiert die gemessene Bewegungsgeschwindigkeit. Die automatische Maximumsuche bleibt im '
                         'eingestellten AZ/EL-Bereich und pausiert bei TX.</p>\n'
                         '<h2>Signalmaximum-Nachführung</h2><p>Bei aktiver QSO-Nachführung kann eine Bandzeile mit '
                         'aktiviertem <strong>Auto peak</strong> die geometrische Peilung anhand des tatsächlich '
                         'empfangenen Signals verfeinern. MadModem verwendet diskrete, begrenzte Messpunkte statt '
                         'kontinuierlicher konischer Bewegung: höchstens 5 Messungen bei reinem Azimutrotor oder 7 bei '
                         'Alt-Az, mit mindestens 90 Sekunden zwischen den Zyklen. Pattern Search ist die empfohlene '
                         'verschleißarme Voreinstellung; Golden Section steht nur für Azimutsysteme und Nelder-Mead '
                         'nur für Alt-Az zur Verfügung. Ein gültiges QSO-Rufzeichen und ein Maidenhead-Locator sind '
                         'erforderlich. Die Suche stoppt vor lokaler TX und kehrt nach dem Lösen des PTT zum logischen '
                         'QSO-Ziel zurück.</p>\n'
                         '<h2>Status und Sicherheit</h2><p>MOV bedeutet Bewegung; RDY bedeutet verbunden und '
                         'angehalten. Die Navigationskugel zeigt aktuelle Richtung, TG-Ziel und mechanische '
                         'Überlappung. Vor automatischer Bewegung Grenzen, Kabelreserve und erreichbaren Stopp '
                         'prüfen.</p>\n'
                         '<h2>Manuelle Steuerung und Speicher</h2><p>Manueller Betrieb ist voreingestellt. '
                         'Azimut/Elevation über Felder oder Regler eingeben, Ziel prüfen und Los drücken. Namen und '
                         'Winkel der vier Speicher lassen sich direkt ohne Antennenbewegung bearbeiten. Position '
                         'abrufen und Los drücken, um den Rotor zu bewegen. QSO-Verfolgung für automatisches Drehen '
                         'ausdrücklich aktivieren; die geometrische Richtung ergibt nicht immer das stärkste Signal. '
                         'Eine zum Controller passende Standardbaudrate wählen.</p>'),
        'logbook_map.html': ('Logbuch und Karte',
                             '<h1>Logbuch und Karte</h1>\n'
                             '<p>Das ADIF-Logbuch sammelt Kontakte aller QSO-fähigen Modi. Nach Rufzeichen, Band, '
                             'Modus, Locator oder UTC-Zeitraum suchen und filtern; anschließend alle Ergebnisse oder '
                             'nur ausgewählte Datensätze exportieren.</p>\n'
                             '<p><strong>QSO-Übertragung per UDP:</strong> unter Einstellungen → Logbuch das Senden an '
                             'den UDP-Server aktivieren und Zieladresse sowie Port einstellen (Standard '
                             '127.0.0.1:2237). Nach dem erfolgreichen Eintrag eines QSO in das lokale ADIF-Logbuch '
                             'sendet MadModem eine WSJT-X/JTDX-kompatible Logged-ADIF-UDP-Nachricht. Ein UDP-Fehler '
                             'verwirft den lokalen Logbucheintrag nicht.</p>\n'
                             '<p>Die QSO-Karte zeigt wahlweise Online- oder Offline-Hintergrund, Maidenhead-Gitter, '
                             'Stationen und Wege vom eigenen QTH. Eine einzige Schaltfläche Ebenen wählt die '
                             'sichtbaren Elemente. Ein gewählter Locator kann auch Rotorziel werden.</p>\n'
                             '<h2>Auswahl oder Contest exportieren</h2><p>Öffnen Sie das Logbuch mit Strg+L oder im '
                             'FT-Feld. Filtern Sie die Tabelle, markieren Sie die gewünschten Zeilen und exportieren '
                             'Sie die Auswahl als ADIF. Gefilterte/alle Einträge nur bei Bedarf wählen. Für Cabrillo '
                             'wählen Sie Contestexport und die Ausgabe nach Name und Datum. Die Liste entsteht aus '
                             'erkannten QSO; Sitzungen derselben Ausgabe werden zusammengefasst. Vorschau prüfen, '
                             'unerwünschte Zeilen ausschließen und fehlende Austausche oder mehrdeutige Zuordnungen '
                             'vor dem Speichern korrigieren. Contest, Datum, Modus und Austausch müssen stimmen; der '
                             'Export erfindet keine Angaben.</p>\n'
                             '<p>Unterstreichung erkennt das Rufzeichenformat; Farben beziehen sich auf das lokale '
                             'Logbuch, nicht auf eine QRZ-Prüfung. Ein Rufzeichen im RX-Text oder QSO-Formular '
                             'auswählen, um es im QRZ-Feld unten rechts anzuzeigen. Die QRZ-Seite direkt öffnen oder '
                             'ein Konto mit QRZ-XML-Zugang für Stationsdaten verbinden. Nur der Benutzername wird '
                             'gespeichert; Passwort und Sitzung bleiben bis zum Beenden von MM im Arbeitsspeicher. '
                             'Abfragen laufen asynchron und werden zehn Minuten zwischengespeichert. QRZ-Daten '
                             'bestätigen weder die Dekodierung noch den aktuellen Standort und ändern keine QSO-Felder '
                             'oder Rotorpositionen.</p>'),
        'audio_cat_ptt.html': ('Audio, CAT und PTT',
                               '<h1>Audio, CAT und PTT</h1>\n'
                               '\n'
                               '<h2>Audio, CAT und PTT</h2><p>Der Tab Audio / PTT / CAT enthält Audiogeräte, '
                               'PTT-Methode, CAT-Polling, Hamlib-Rigmodell und sichere Tests. Der CAT-Test liest die '
                               'Frequenz und aktiviert niemals PTT. Decoderseitige Software-AGC wird nur dort '
                               'angezeigt, wo sie sinnvoll ist, zum Beispiel in den CW-Modeinstellungen unter '
                               'AFC.</p>\n'
                               '<h2>FT4/FT8 Split-Betrieb</h2><p>In den Radio/CAT-Einstellungen stehen <b>Kein</b>, '
                               '<b>Rig</b> und <b>Fake It</b> zur Verfügung. Rig verwendet den nativen Split-Betrieb '
                               'des Transceivers über Hamlib; Hamlib übernimmt die physische VFO/Bank-Zuordnung. Fake '
                               'It stimmt den aktuellen VFO vor TX vorübergehend um und stellt ihn nach PTT wieder '
                               'her. Beide benötigen CAT und halten das erzeugte FT-TX-Audio durch '
                               '500-Hz-Abstimmschritte zwischen 1500 und 2000 Hz.</p>\n'
                               '<h2>Ports und Funkgerätefilter</h2><p>Wählen Sie den richtigen Hamlib-Hersteller und '
                               'das Modell, dann den CAT-Port und eine zum Funkgerät passende Standardbaudrate. Der '
                               'Port kann auch eingegeben werden. CAT-PTT nutzt diese Verbindung; der separate '
                               'PTT-Port dient RTS/DTR und ist keine CAT-Modellnummer. Öffnen Sie denselben Port nicht '
                               'unabhängig für CAT und serielle PTT. Testen Sie zunächst CAT-Lesezugriffe. Gemeldeter '
                               'Modus und Filterbreite unterstützen die Anzeige, stellen herausgefiltertes Audio aber '
                               'nicht wieder her. AFSK-Audio-TX und Hardware-FSK/CW-Tastung sind verschiedene Wege: '
                               'Dateneingang und Audioführung prüfen.</p>'),
        'radio_telescope.html': ('Radioteleskop',
                                 '<h1>Radioteleskop</h1><p>Der Radioteleskop-Modus arbeitet nur im Empfang und '
                                 'kartiert die relative Funkrauschleistung am sichtbaren Alt-Az-Himmel. Er steuert den '
                                 'konfigurierten Rotor und speichert für jede an die Antennenkeule angepasste '
                                 'hexagonale Zelle einen integrierten Messwert.</p>\n'
                                 '<h2>Vor dem Scan</h2><ol><li>Alt-Az-Rotorprofil, Grenzen, Ruheposition und Not-Aus '
                                 'konfigurieren und testen.</li><li>Die Antennenkeulenbreite im Rotorprofil eintragen; '
                                 'daraus wird die Größe des Hexagonrasters bestimmt.</li><li>Untere und obere '
                                 'Audiofrequenz sowie Beruhigungs- und Integrationszeit wählen.</li><li>Empfänger, '
                                 'Audioeingang und gewähltes Band prüfen.</li></ol>\n'
                                 '<h2>Scan ausführen</h2><p>Scan starten fährt die Antenne bei Bedarf zuerst in die '
                                 'erforderliche Anfangsposition. Die Steuerung zielt auf die Mitte jeder Zelle, wartet '
                                 'auf das mechanische Einschwingen, integriert das gewählte Audioband und speichert '
                                 'das Ergebnis. Endpunktbehandlung, Richtungswechsel und Rückkehr zur Position vor dem '
                                 'Scan hängen vom aktiven Rotorprofil und den Scan-Einstellungen ab.</p>\n'
                                 '<h2>Karte und Daten</h2><p>Die Live-Karte verwendet halbtransparente, benachbarte '
                                 'Hexagone über dem Gradnetz. Die Messwerte werden für die Farbskala logarithmisch '
                                 'normalisiert. Messwertliste und CSV-Export dienen der numerischen Auswertung; Karte '
                                 'zurücksetzen löscht die aktuellen Scandaten.</p>\n'
                                 '<h2>Sicherheit</h2><p>Der Modus sendet nicht, kann aber eine große Antennenanlage '
                                 'automatisch bewegen. Ein Scan darf erst nach Prüfung von Azimut-/Elevationsgrenzen, '
                                 'Kabelaufwicklung, Hindernissen und einer erreichbaren Stoppmöglichkeit gestartet '
                                 'werden. Ohne angeschlossenen Rotor muss MadModem diesen Zustand melden und darf '
                                 'keinen realen Scan vortäuschen.</p>'),
        'ft8_ft4.html': ('FT4 / FT8',
                         '<h1>FT4 / FT8</h1>\n'
                         '<p>Ein Band wählen, um das Funkgerät per CAT auf die FT-Standardfrequenz zu stellen. Grün '
                         'kennzeichnet RX und Rot TX im Wasserfall; ein Doppelklick auf eine Decodierung wählt die '
                         'Gegenstation und bereitet die Nachrichtenfolge vor.</p>\n'
                         '<h2>QSO-Zeitsteuerung</h2><p>Während eines aktiven QSOs decodieren FT8 und FT4 zuerst eine '
                         'begrenzte Gruppe um die Audiofrequenz der Gegenstation. Eine Antwort mit beiden Rufzeichen '
                         'erreicht so den Sequenzer vor dem restlichen Band. Bei einem Fehlschlag läuft die normale '
                         'Breitbanddecodierung weiter.</p>\n'
                         '<h2>Sequenzstatus</h2><p>Die Uhr zeigt die aktuelle Periode und die Zeit bis zur nächsten '
                         'TX. Das kompakte Banner unterscheidet RX, Warten auf den Zeitschlitz, die nächste geplante '
                         'TX und die laufende Aussendung.</p>\n'
                         '<h2>Station und Diagnose</h2><p>Vor dem Senden gültiges Rufzeichen und Locator unter '
                         'Einstellungen → Benutzer/QTH eintragen. Das Laufzeitprotokoll zeigt Zeitschlitz-, Decoder-, '
                         'CAT- und PTT-Diagnosen. WAV analysieren decodiert eine Aufnahme, ohne PTT oder TX-Scheduler '
                         'zu aktivieren.</p>\n'
                         '<h2>Split-Betrieb</h2><p>Bei aktiviertem CAT hält der Split-Betrieb den Soundkarten-TX-Ton '
                         'im sauberen Bereich von 1500–2000 Hz und bewahrt gleichzeitig die vom roten TX-Marker '
                         'gewählte HF-Frequenz. Ein Marker bei 900 Hz wird z. B. zu 1900 Hz Audio mit −1000 Hz '
                         'CAT-Abstimmverschiebung; 2300 Hz wird zu 1800 Hz Audio mit +500 Hz. <b>Rig</b> verwendet den '
                         'nativen Split-Betrieb des Transceivers über Hamlib; Hamlib übernimmt die physische '
                         'VFO/Bank-Zuordnung. <b>Fake It</b> stimmt den aktuellen VFO bei jedem TX/RX-Wechsel um. '
                         'Schlägt die CAT-Transaktion fehl, wird TX ohne stillen Fallback abgebrochen.</p>\n'
                         '<h2>CQ und Logbuch</h2><p>Die CQ-Zielauswahl bereitet einen allgemeinen oder gerichteten Ruf '
                         'wie DX, USA oder JA vor. Nachricht vor TX prüfen. Logbuch öffnen im FT-Feld oder Strg+L '
                         'zeigt gespeicherte Kontakte. Eine wartende Nachricht beweist keine Audioaussendung: Bei '
                         'ausgelassenen Perioden TX-Status und Laufzeitprotokoll prüfen. Stop beendet TX und '
                         'ausstehende Starts.</p>'),
        'cw.html': ('CW / Morse',
                    '<h1>CW / Morse</h1>\n'
                    '<h2>Zwei ausgewählte Empfänger</h2><p>Linksklick im Wasserfall wählt den grünen RX A; Rechtsklick '
                    'aktiviert oder stimmt den blauen RX B ab. Beide haben eigene Textfelder, Löschtasten, '
                    'automatische/manuelle WPM, AFC und Filter. Auto WPM ermittelt das Tempo; bei bekannter '
                    'Geschwindigkeit ist manuelle Vorgabe möglich. Ein zu enges oder falsch zentriertes Filter kann '
                    'Tastinformationen abschneiden.</p>\n'
                    '<h2>Bandskimmer</h2><p>Aktivieren Sie <b>Skimmer</b> im CW-Feld und wählen Sie daneben '
                    '<b>Text</b> oder <b>Nur CQ-Rufzeichen</b>. Bis zu 16 unabhängige Träger zwischen 100 und 3500 Hz '
                    'im empfangenen Audio werden mit eigener automatischer Zeit- und Frequenzverfolgung dekodiert. RX '
                    'A/B bleiben verfügbar.</p><p>Text läuft senkrecht neben jedem Träger; das neueste Zeichen steht '
                    'unten. Spalten vermeiden benachbarte Spuren und Texte. <b>+N · zoom</b> zählt wegen Platzmangel '
                    'ausgeblendete Spalten: Vergrößern Sie den Bereich. Die CQ-Ansicht verlangt zwei gleiche '
                    'Rufzeichen im CQ-Kontext; eine Antwort allein gilt nicht als CQ. Eine Beschriftung ist kein '
                    'bestätigter Logeintrag.</p>\n'
                    '<h2>Funkgerät, TX und Diagnose</h2><p>Der Skimmer sieht nur das vom Funkgerät durchgelassene '
                    'Audio. Ein 250-Hz-CW-Filter liefert keine ganze 3-kHz-Bandbreite. Wählen Sie einen breiteren '
                    'Empfang für mehrere Signale oder ein enges Filter für eine schwierige Station. USB-D und CW '
                    'können unterschiedliche Filter und Audioführungen haben. Zentrieren Sie das Signal vor einem '
                    'Empfindlichkeitsvergleich im tatsächlichen Filter.</p><p>Die sechs Makrotasten verwenden normale '
                    'Texte oder das aktive CW-Contestprofil. Bei CW-Audio-TX folgt die Zeichenmarkierung der '
                    'Wiedergabe. Die Diagnose beobachtet den ausgewählten Empfänger ohne Eingriff. Datei → '
                    'RX-Audioaufnahme starten (Strg+Umschalt+R) speichert den normalisierten Monoeingang. Rauschen, '
                    'Fading und überlagerte Signale können weiterhin Fehler verursachen.</p>\n'
                    '<p>Der Bandskimmer läuft in einem eigenen Thread mit begrenzter Audiowarteschlange. Seine '
                    'Kapazität passt sich zwischen 2 und 16 Empfängern an, um Rechenreserve zu lassen. Bei Überlast '
                    'wird nur der Skimmerverlauf verworfen, niemals der Verlauf von RX A/B. Der CW-Status zeigt die '
                    'Kanalgrenze und die Anzahl der Skimmerüberläufe.</p>\n'
                    '<p>CW-Senden im CW-Bedienfeld öffnen. Audioton über SSB/Data verwendet das bisherige '
                    'Audioverfahren; Serielle KEY-Tastung (RTS/DTR) verwendet eine Schnittstelle am CW-Tasteingang. '
                    'Tatsächlichen COM-Port und KEY-Leitung wählen, Funkgerät auf CW stellen und ohne PTT-Leitung '
                    'BK-IN aktivieren. Die andere Leitung desselben Ports kann PTT mit einstellbarem Vor-/Nachlauf '
                    'liefern; KEY und PTT müssen verschieden sein. Serielle KEY-Tastung sendet kein TX-Audio und '
                    'umgeht die CAT-Betriebsartumschaltung von Audio-CW, daher erfolgt kein Wechsel zu USB-D. WPM, '
                    'Text und Contest-Makros bleiben gemeinsam; die Zeichenmarkierung folgt den KEY-Flanken. USB und '
                    'Betriebssystem garantieren weder vollständiges QSK noch Hardware-Keyer-Präzision.</p>\n'
                    '<p>Ein eigener KEY-Port erhält CAT. Für einen gemeinsamen seriellen CAT-Port CAT-Flusssteuerung '
                    'Keine und DTR sowie RTS auf OFF in Audio/PTT/CAT einstellen. MM schließt CAT während der '
                    'Nachricht und verbindet nach Schließen des KEY-Ports erneut. Stop unterbricht die '
                    'Punkt-/Strichwartezeit und versucht KEY/PTT freizugeben. Ohne Bestätigung bleibt TX gesperrt: '
                    'Schnittstelle erneut anschließen und mit Stop nur OFF wiederholen. Übermäßige Verspätung beendet '
                    'die Nachricht statt Aufholbursts zu senden. Verkabelung und Zeitverhalten vor Contestbetrieb am '
                    'tatsächlichen Funkgerät prüfen.</p>'),
        'index.html': ('MM-Hilfe',
                       '<h1>MadModem-Hilfe</h1><p>MadModem vereint Digitalmodi, Audio/CAT/PTT, FT4/FT8, '
                       'Rotorsteuerung, Radioteleskop, Planer, Logbuch und QSO-Karte in einer '
                       "Qt-Oberfläche.</p><ul><li><a href='quickstart.html'>Schnellstart</a></li><li><a "
                       "href='audio_cat_ptt.html'>Audio, CAT und PTT</a></li><li><a href='waterfall.html'>Wasserfall "
                       "und Marker</a></li><li><a href='text_modes.html'>Textmodi</a></li><li><a href='cw.html'>CW / "
                       "Morse</a></li><li><a href='ft8_ft4.html'>FT4 / FT8</a></li><li><a "
                       "href='rotator.html'>Rotor</a></li><li><a "
                       "href='radio_telescope.html'>Radioteleskop</a></li><li><a "
                       "href='scheduler.html'>Planer</a></li><li><a href='logbook_map.html'>Logbuch und "
                       "Karte</a></li><li><a href='troubleshooting.html'>Fehlersuche</a></li></ul>"),
        'quickstart.html': ('Schnellstart',
                            '<h1>Schnellstart</h1>\n<h2>Erste Sitzung</h2><ol><li>Passendes Paket installieren oder portables Archiv entpacken. Unter Linux portabel AppRun starten.</li><li>Rufzeichen und Locator unter Einstellungen → Benutzer/QTH eingeben.</li><li>Unter Audio / PTT / CAT Ein-/Ausgang, tatsächliches Modell und Verbindung wählen. CAT-Lesen testen, dann PTT und Audio mit geeigneter geringer Leistung prüfen.</li><li>Modus wählen und RX starten. Audio ohne Übersteuerung einstellen und Marker abstimmen. UTC-Uhr für FT4/FT8 synchronisieren.</li><li>Nachricht vor TX vorbereiten und prüfen. Stop beendet TX und ausstehende Starts.</li><li>Skimmer in CW oder RTTY überwacht mehrere Signale mit Text- oder CQ-Ansicht. Ein enges Funkgerätefilter begrenzt das Suchband.</li><li>Strg+L öffnet das Logbuch. Für ADIF filtern/auswählen; für Cabrillo Contest-Ausgabe wählen und QSO-Vorschau prüfen.</li><li>Fenster an Kanten und Ecken vergrößern. Vor Austausch einer portablen Kopie settings.mad, ADIF-Logs und Aufnahmen sichern.</li></ol>\n<h2>Aktualisierungen</h2><p>Beim Start prüft MM stabile Veröffentlichungen von l-papadopol/MM auf GitHub. Das Hilfemenü bietet eine manuelle Prüfung und einen Schalter für die Startprüfung. Entwürfe, Vorabversionen sowie gleiche oder ältere Versionen werden ignoriert. Bestätigen Sie zuerst den Download und dann das Schließen von MM zur Installation. Beenden Sie zuvor TX und den Automatikbetrieb. Benötigt werden ein passendes Paket und SHA256SUMS.txt. Verwaltete Installationen öffnen ihr natives Installationsprogramm; Lizenz- und Systemfreigaben bleiben erforderlich. Portable Kopien bleiben portabel: Neben dem Programmordner wird eine vollständige Sicherung angelegt, Einstellungen und Logbücher bleiben erhalten, und MM startet nach einer zeitlich begrenzten Versionsprüfung neu. Schlägt diese fehl, wird der vorherige Ordner wiederhergestellt. Behalten Sie die Sicherung, bis das Update geprüft wurde. Windows behält die portable CPU-Variante; das Installationsprogramm wählt automatisch. Die automatische Linux-Auswahl unterstützt nur Ubuntu 24.04 und Fedora 43. Ab Quellrevision R4 werden auch automatische Tags wie build-0.6.4-N akzeptiert: pre-release auf GitHub deaktivieren und Latest aktivieren. Der Tag kann unverändert bleiben. Die öffentliche Version muss höher sein; ein weiterer Build derselben Version löst kein Update aus. Ältere Clients benötigen einen numerischen Tag oder eine erste manuelle Installation.</p>')},
 'no': {'waterfall.html': ('Vannfall og markører',
                           '<h1>Vannfall og markører</h1>\n'
                           '<p>Vannfallet viser lydbåndet som brukes av valgt modus. Venstreklikk et signal for å '
                           'flytte RX-markøren; i FT4/FT8 flytter høyreklikk TX-markøren. FT- og RTTY-etiketter over '
                           'spekteret er valgfrie.</p>\n'
                           '<h2>Zoom og flytting</h2><p>Musehjulet zoomer rundt pekeren. Shift+hjulet, et horisontalt '
                           'hjul eller dra med midtknappen flytter utsnittet. Venstre dobbeltklikk gjenoppretter hele '
                           'båndet. Markører og overlegg forblir knyttet til den virkelige lydfrekvensen.</p>\n'
                           '<h2>CW- og RTTY-skimmere</h2><p>Tekst og CQ-kallesignaler styres fra tilhørende '
                           'Modus-panel. Tekst bruker separate loddrette kolonner, CQ bruker etiketter. Zoom inn ved '
                           'tette signaler. Skimmer erstatter RTTY-tekstsporet for valgt stasjon. Visningene starter '
                           'ikke TX og lagrer ikke QSO.</p>\n'
                           '<p>Dra den horisontale skillelinjen over fossefallet for å endre høyden. Høyere visninger '
                           'viser flere tegn per skimmerkolonne; høyden huskes. Hele skalaen fra 100–3000 Hz viser '
                           '100, 400, 700, 1000, 1400, 1800, 2200, 2600 og 3000 Hz. Ved zoom brukes avrundede '
                           'frekvenser på riktige posisjoner.</p>'),
        'text_modes.html': ('Tekstmoduser',
                            '<h1>Tekstmoduser</h1>\n'
                            '<h2>RTTY: valgt stasjon</h2><p>Velg forhåndsinnstilling for baud/skift og normal eller '
                            'omvendt polaritet, og plasser Mark/Space på signalet. Terminal, AFC, makroer og '
                            'konkurranseskjema gjelder dette paret. Bruk egendefinerte verdier bare ved andre '
                            'parametere. Tekstsporet for valgt stasjon er '
                            'valgfritt.</p><h2>RTTY-båndskimmer</h2><p>Aktiver <b>Skimmer</b> og velg <b>Tekst</b> '
                            'eller <b>Bare CQ-kallesignaler</b>. <b>Kanaler</b> begrenser samtidige mottakere til '
                            '2–16, med 12 som standard. Hvert par har egen Baudot-bokstav/tall-tilstand og tegntiming. '
                            'Alle bruker valgt baudrate, skift og polaritet; blandede RTTY-formater gjenkjennes ikke '
                            'automatisk.</p><p>Søket dekker mottatt lyd fra 100 til 3500 Hz og følger parenes frekvens '
                            'uten å endre skiftet. Tekst ruller loddrett; CQ-visning krever to like kallesignaler i '
                            'CQ-sammenheng. Nabotekst og Mark/Space-spor holdes fri. <b>+N · zoom</b> betyr at noen '
                            'kolonner trenger mer plass. Radiofilter, overlappende par, QRM og dekodingsfeil begrenser '
                            'resultatet. Bruk bredere radiofilter for flere stasjoner.</p><p>Skimmeren velger ikke '
                            'motstasjon, fyller ikke ut eller lagrer QSO, flytter ikke rotatoren og starter ikke TX. '
                            'Klikk ønsket par og kontroller terminalen før svarmakroen. Slett RX, frekvens- eller '
                            'formatendring og manglende lyd nullstiller berørt sporing. Skimmertekst slettes etter '
                            'lokal TX. Når Skimmer slås av, blir det valgfrie tekstsporet for valgt stasjon '
                            'tilgjengelig igjen.</p><h2>Makroer og konkurranse</h2><p>Vannfallsmakroene virker også '
                            'utenfor konkurranser. Velg konkurransen og kontroller egen utveksling før svar. '
                            'Kontroller motstasjon og mottatt utveksling før logging.</p><h2>PSK, MFSK og Feld '
                            'Hell</h2><p>Velg modus, still markøren og start RX. Baudrate, filter og AFC avhenger av '
                            'modus. Makroene bruker stasjonsdata fra Innstillinger.</p>'),
        'scheduler.html': ('Planlegger',
                           '<h1>Planlegger</h1>\n'
                           '<p>Planleggeren bruker CAT til å gjennomføre en daglig UTC-plan for bånd- og '
                           'frekvensendringer. Hver rad angir tid, modusgruppe og frekvens; FT4/FT8 kan bruke '
                           'standardfrekvensen for valgt bånd.</p>\n'
                           '<h2>Trygt frekvensskifte</h2><p>En planlagt endring venter mens TX eller et FT-QSO er '
                           'aktivt. Den endrer bare radioens frekvens/bånd og starter aldri sending. Hvis CAT er '
                           'avslått eller frakoblet, meldes hendelsen uten at radioen stilles om.</p>\n'
                           '<p>Planen aktiveres separat for hver støttet modusgruppe. Modusfanen viser om planen er '
                           'aktiv og om en endring venter.</p>'),
        'troubleshooting.html': ('Feilsøking',
                                 '<h1>Feilsøking</h1>\n'
                                 '<h2>Ingen dekoding i mottak</h2><p>Kontroller at RX kjører, riktig lydinngang er '
                                 'valgt og nivået ligger over støygulvet uten klipping. Sett modusmarkøren på '
                                 'signalet. FT4/FT8 krever også nøyaktig UTC-klokke.</p>\n'
                                 '<h2>CAT eller båndskifte virker ikke</h2><p>Kontroller Hamlib-modell, port eller '
                                 'nettverksadresse med CAT-lesetesten. Valg av FT-bånd stiller bare standardfrekvensen '
                                 'når CAT er tilkoblet.</p>\n'
                                 '<h2>TX starter ikke</h2><p>Angi gyldig kallesignal og lokator under Innstillinger → '
                                 'Bruker/QTH. Kontroller deretter TX-lydutgang, PTT-metode og radioens '
                                 'datamodusruting. Kjøretidsloggen viser hvorfor en FT-sending ble blokkert.</p>\n'
                                 '<h2>Rotoren beveger seg ikke</h2><p>Bruk en forbindelse som er adskilt fra '
                                 'radio-CAT, kontroller mekaniske grenser og MOV/RDY-lampene. Omgå aldri en meldt '
                                 'grense eller nødstopp.</p>'),
        'rotator.html': ('Rotor',
                         '<h1>Rotor</h1>\n'
                         '<p>Rotorstyring er uavhengig av radio-CAT. Rotor 1/2/3 har hver sin Hamlib-forbindelse, '
                         'mekaniske geometri, grenser, parkposisjon og båndtilordning.</p>\n'
                         '<h2>Peiling</h2><p>Skriv inn Maidenhead-lokator, land/DXCC eller prefiks for å beregne '
                         'retning og avstand fra eget QTH. Manuell asimut/elevasjon, QSO-sporing og Måne-/EME-sporing '
                         'bruker aktiv profil.</p>\n'
                         '<h2>Geometri og kalibrering</h2><p>Velg virkelig skala: 360° stopp ved nord eller sør, Yaesu '
                         '450° overlapp eller egendefinert område. Automatisk kalibrering oppdaterer målt '
                         'bevegelseshastighet. Automatisk makssøk holder seg innen valgt AZ/EL-område og pauser under '
                         'TX.</p>\n'
                         '<h2>Sporing av signalmaksimum</h2><p>Når QSO-sporing er aktiv, kan en båndrad med '
                         '<strong>Auto peak</strong> aktivert finjustere geometrisk peiling fra det faktisk mottatte '
                         'signalet. MadModem bruker diskrete og hastighetsbegrensede målepunkter, ikke kontinuerlig '
                         'konisk bevegelse: maksimalt 5 målinger med ren asimutrotor eller 7 med Alt-Az, og minst 90 '
                         'sekunder mellom syklusene. Pattern search er anbefalt standard med lav slitasje; Golden '
                         'section er bare tilgjengelig for asimutsystemer og Nelder-Mead bare for Alt-Az. Gyldig '
                         'QSO-kallesignal og Maidenhead-lokator kreves. Søket stopper før lokal TX og går tilbake til '
                         'det logiske QSO-målet etter at PTT er sluppet.</p>\n'
                         '<h2>Status og sikkerhet</h2><p>MOV betyr bevegelse; RDY betyr tilkoblet og stanset. '
                         'Navigasjonskulen viser gjeldende retning, TG-mål og mekanisk overlapp. Kontroller grenser, '
                         'kabelvridning og tilgjengelig stopp før automatisk bevegelse.</p>\n'
                         '<h2>Manuell styring og minner</h2><p>Manuell drift er standard. Bruk felter eller '
                         'skyveknapper for asimut/elevasjon, kontroller målet og trykk Gå. Navn og vinkler for fire '
                         'minner kan redigeres direkte uten antennebevegelse. Hent en lagret posisjon og trykk Gå for '
                         'å flytte rotatoren. Aktiver QSO-sporing uttrykkelig for automatisk retning; geometrisk '
                         'retning gir ikke alltid sterkest signal. Velg standard baudrate som samsvarer med '
                         'kontrolleren.</p>'),
        'logbook_map.html': ('Loggbok og kart',
                             '<h1>Loggbok og kart</h1>\n'
                             '<p>ADIF-loggboken samler kontakter fra alle QSO-moduser. Søk og filtrer etter '
                             'kallesignal, bånd, modus, lokator eller UTC-intervall, og eksporter alle treff eller '
                             'bare valgte poster.</p>\n'
                             '<p><strong>QSO-logging via UDP:</strong> under Innstillinger → Loggbok aktiver sending '
                             'til UDP-server og angi måladresse og port (standard 127.0.0.1:2237). Etter at et QSO er '
                             'lagt til i den lokale ADIF-loggen, sender MadModem en WSJT-X/JTDX-kompatibel Logged ADIF '
                             'UDP-melding. En UDP-feil fjerner aldri den lokale loggposten.</p>\n'
                             '<p>QSO-kartet kan vise nett- eller lokal bakgrunn, Maidenhead-rutenett, stasjoner og '
                             'linjer fra eget QTH. Én Lag-knapp velger synlige elementer. En valgt lokator kan også '
                             'brukes som rotormål.</p>\n'
                             '<h2>Eksporter utvalg eller konkurranse</h2><p>Åpne loggboken med Ctrl+L eller fra '
                             'FT-panelet. Filtrer tabellen, velg ønskede rader og eksporter utvalget som ADIF. Velg '
                             'filtrerte/alle bare når det er hensikten. For Cabrillo velger du konkurranseeksport og '
                             'utgave etter navn og dato. Listen bygges fra gjenkjente QSO-er; økter fra samme utgave '
                             'samles. Kontroller forhåndsvisningen, utelat uønskede rader og rett manglende '
                             'utvekslinger eller tvetydige tilordninger før lagring. Konkurranse, dato, modus og '
                             'utveksling må være riktige; eksporten finner ikke på data.</p>\n'
                             '<p>Understreking gjenkjenner kallesignalformatet; fargene gjenspeiler lokal loggbok, '
                             'ikke QRZ-verifisering. Velg et kallesignal i RX-teksten eller QSO-skjemaet for å vise '
                             'det i QRZ-panelet nederst til høyre. Åpne QRZ-siden direkte, eller koble til en konto '
                             'med QRZ XML-tilgang for stasjonsdetaljer. Bare brukernavnet lagres; passord og økt '
                             'forblir i minnet til MM lukkes. Oppslag er asynkrone og hurtiglagres i ti minutter. '
                             'QRZ-data bekrefter ikke dekodingen eller gjeldende sendeposisjon og overskriver aldri '
                             'QSO-felt eller flytter rotoren.</p>'),
        'audio_cat_ptt.html': ('Lyd, CAT og PTT',
                               '<h1>Lyd, CAT og PTT</h1>\n'
                               '\n'
                               '<h2>Lyd, CAT og PTT</h2><p>Audio / PTT / CAT-fanen inneholder lydenheter, PTT-metode, '
                               'CAT-polling, Hamlib-rigmodell og trygge tester. CAT-testen leser frekvens og aktiverer '
                               'aldri PTT.</p>\n'
                               '<h2>FT4/FT8 Split-operasjon</h2><p>Radio/CAT-innstillingene tilbyr <b>Ingen</b>, '
                               '<b>Rig</b> og <b>Fake It</b>. Rig bruker radioens native split via Hamlib, som '
                               'håndterer fysisk VFO/bank-kartlegging; Fake It stiller midlertidig om gjeldende VFO '
                               'før TX og gjenoppretter den etter PTT. Begge krever CAT og holder generert FT TX-lyd '
                               'mellom 1500 og 2000 Hz ved å flytte radiofrekvensen i 500 Hz-trinn.</p>\n'
                               '<h2>Porter og radiofiltre</h2><p>Velg riktig Hamlib-produsent og modell, deretter '
                               'CAT-port og en standard baudrate som samsvarer med radioen. Porten kan også skrives '
                               'inn. CAT-PTT bruker denne tilkoblingen; separat PTT-port er for RTS/DTR og er ikke '
                               'CAT-modellnummeret. Unngå å åpne samme port uavhengig for CAT og seriell PTT. Test '
                               'CAT-lesing før TX. Rapportert modus og filterbredde støtter visningen, men '
                               'gjenoppretter ikke filtrert lyd. AFSK-lydsending og maskinvarebasert FSK/CW-nøkling er '
                               'ulike signalveier: kontroller datainngang og lydruting.</p>'),
        'radio_telescope.html': ('Radioteleskop',
                                 '<h1>Radioteleskop</h1><p>Radioteleskop er en ren mottaksmodus som kartlegger relativ '
                                 'radiostøyeffekt over den synlige Alt-Az-himmelen. Den styrer den konfigurerte '
                                 'rotoren og lagrer én integrert måling for hver sekskantcelle som er dimensjonert '
                                 'etter antennens strålebredde.</p>\n'
                                 '<h2>Før skanningen</h2><ol><li>Konfigurer og test Alt-Az-rotorprofil, grenser, '
                                 'hvileposisjon og nødstopp.</li><li>Angi antennens strålebredde i rotorprofilen; den '
                                 'bestemmer størrelsen på sekskantcellene.</li><li>Velg nedre og øvre lydfrekvens, '
                                 'stabiliseringstid og integrasjonstid.</li><li>Kontroller mottaker, lydinngang og '
                                 'valgt bånd.</li></ol>\n'
                                 '<h2>Kjøre en skanning</h2><p>Start skanning fører først antennen til nødvendig '
                                 'startposisjon når det trengs. Styringen peker mot midten av hver celle, venter på '
                                 'mekanisk stabilisering, integrerer valgt lydbånd og lagrer resultatet. Endepunkter, '
                                 'retningsvending og retur til posisjonen før skanningen styres av aktiv rotorprofil '
                                 'og skanneinnstillinger.</p>\n'
                                 '<h2>Kart og data</h2><p>Live-kartet bruker halvtransparente, tilstøtende sekskanter '
                                 'over gradnettet. Målingene normaliseres logaritmisk for fargekartet. Prøvelisten og '
                                 'CSV-eksport brukes til numerisk analyse; Tilbakestill kart sletter gjeldende '
                                 'skannedata.</p>\n'
                                 '<h2>Sikkerhet</h2><p>Modusen sender ikke, men kan flytte et stort antennesystem '
                                 'automatisk. Start aldri en skanning før asimut-/elevasjonsgrenser, kabelvridning, '
                                 'hindringer og en tilgjengelig stoppmetode er kontrollert. Uten tilkoblet rotor skal '
                                 'MadModem melde tilstanden i stedet for å late som en fysisk skanning er utført.</p>'),
        'ft8_ft4.html': ('FT4 / FT8',
                         '<h1>FT4 / FT8</h1>\n'
                         '<p>Velg et bånd for å stille radioen via CAT til standard FT-frekvens. Grønt viser RX og '
                         'rødt TX i fossefallet; dobbeltklikk en dekoding for å velge motparten og klargjøre '
                         'meldingssekvensen.</p>\n'
                         '<h2>QSO-timing</h2><p>Under et aktivt QSO dekoder FT8 og FT4 først en avgrenset gruppe rundt '
                         'motpartens lydfrekvens. Et svar med begge kallesignalene kan dermed nå sekvenseren før '
                         'resten av båndet er ferdig. Ved bom fortsetter vanlig bredbåndsdekoding.</p>\n'
                         '<h2>Sekvensstatus</h2><p>Klokken viser gjeldende periode og tid til neste TX. Det kompakte '
                         'banneret skiller mellom RX, venting på tidsluke, neste planlagte TX og pågående '
                         'sending.</p>\n'
                         '<h2>Stasjon og diagnostikk</h2><p>Angi gyldig kallesignal og lokator under Innstillinger → '
                         'Bruker/QTH før sending. Bruk kjøretidsloggen for tidsluke-, dekoder-, CAT- og '
                         'PTT-diagnostikk. Analyser WAV dekoder et opptak uten å aktivere PTT eller '
                         'TX-planlegger.</p>\n'
                         '<h2>Split-operasjon</h2><p>Med CAT aktivert holder Split-operasjon lydkortets TX-tone i det '
                         'rene området 1500–2000 Hz samtidig som RF-frekvensen valgt av den røde TX-markøren bevares. '
                         'En markør på 900 Hz blir for eksempel 1900 Hz lyd med −1000 Hz CAT-forskyvning; 2300 Hz blir '
                         '1800 Hz lyd med +500 Hz. <b>Rig</b> bruker radioens native split via Hamlib, som håndterer '
                         'fysisk VFO/bank-kartlegging; <b>Fake It</b> stiller om gjeldende VFO ved hver '
                         'TX/RX-overgang. Hvis CAT-transaksjonen feiler, avbrytes TX uten stille fallback.</p>\n'
                         '<h2>CQ og loggbok</h2><p>CQ-målvelgeren forbereder et generelt eller rettet oppkall som DX, '
                         'USA eller JA. Kontroller meldingen før TX. Åpne loggbok i FT-panelet eller Ctrl+L viser '
                         'lagrede kontakter. En ventende melding beviser ikke at lyd ble sendt: sjekk TX-status og '
                         'kjøretidsloggen ved hopp over perioder. Stop avbryter TX og ventende starter.</p>'),
        'cw.html': ('CW / Morse',
                    '<h1>CW / Morse</h1>\n'
                    '<h2>To valgte mottakere</h2><p>Venstreklikk i vannfallet velger grønn RX A; høyreklikk aktiverer '
                    'eller stiller inn blå RX B. Begge har egen tekstvisning, sletting, automatisk/manuell WPM, AFC og '
                    'filter. Auto WPM finner hastigheten; bruk manuell WPM når hastigheten er kjent. Et for smalt '
                    'eller feil sentrert filter kan fjerne nøklingsinformasjon.</p>\n'
                    '<h2>Båndskimmer</h2><p>Aktiver <b>Skimmer</b> i CW-panelet og velg <b>Tekst</b> eller <b>Bare '
                    'CQ-kallesignaler</b> ved siden av. Opptil 16 uavhengige bærebølger dekodes mellom 100 og 3500 Hz '
                    'i mottatt lyd, hver med egen automatisk tids- og frekvenssporing. RX A/B er fortsatt '
                    'tilgjengelige.</p><p>Teksten ruller loddrett ved hver bærebølge, med nyeste tegn nederst. '
                    'Kolonnene unngår nabospor og annen tekst. <b>+N · zoom</b> viser antall skjulte kolonner når '
                    'plassen ikke strekker til: zoom inn på signalene. CQ-visningen krever to like kallesignaler i '
                    'CQ-sammenheng; et svar alene er ikke CQ. En etikett er ikke et bekreftet QSO i loggen.</p>\n'
                    '<h2>Radio, TX og diagnostikk</h2><p>Skimmeren ser bare lyden som passerer radiofilteret. Et '
                    'CW-filter på 250 Hz gir ikke hele 3 kHz-båndet. Bruk bredere mottak for flere signaler eller et '
                    'smalt filter for én vanskelig stasjon. USB-D og CW kan ha ulik filtrering og lydruting. Sentrer '
                    'signalet i det faktiske filteret før du sammenligner følsomhet.</p><p>De seks makroknappene '
                    'bruker vanlige tekster eller aktiv CW-konkurranseprofil. Ved CW-lydsending følger tegnmarkeringen '
                    'avspillingen. Diagnostikk observerer valgt mottaker uten å endre avgjørelsene. Fil → Start '
                    'RX-lydopptak (Ctrl+Shift+R) lagrer normalisert monolyd. Støy, fading og overlappende signaler kan '
                    'fortsatt gi feil.</p>\n'
                    '<p>Båndskimmeren kjører i en egen tråd med en begrenset lydkø. Kapasiteten tilpasses fra 2 til 16 '
                    'mottakere for å beholde ledig prosessorkapasitet. Overbelastning forkaster bare '
                    'skimmerhistorikken, aldri historikken til RX A/B. CW-statusen viser kanalgrensen og antall '
                    'køoverløp i skimmeren.</p>\n'
                    '<p>Åpne CW-sending i CW-panelet. Velg Lydtone via SSB/Data for eksisterende lydmetode, eller '
                    'Seriell KEY (RTS/DTR) for et grensesnitt koblet til CW-nøkkelinngangen. Velg faktisk COM-port og '
                    'KEY-linje, sett radioen i CW og aktiver BK-IN uten PTT-linje. Den andre linjen på samme port kan '
                    'gi PTT med justerbar forsinkelse før/etter; KEY og PTT må være forskjellige linjer. Seriell KEY '
                    'sender ingen TX-lyd og omgår CAT-modusbytte for lyd-CW, så radioen skifter ikke til USB-D. WPM, '
                    'tekst og konkurransemakroer deles med lyd-CW; tegnmarkeringen følger KEY-pulsene. USB og '
                    'operativsystemet garanterer ikke full QSK eller presisjonen til en maskinvarenøkkel.</p>\n'
                    '<p>En egen KEY-port beholder CAT. For å dele CAT-serieporten velger du CAT-flytkontroll Ingen og '
                    'setter DTR og RTS til OFF i Audio/PTT/CAT. MM lukker CAT under meldingen og kobler til igjen '
                    'etter at nøkkelen har lukket porten. Stop avbryter ventetiden for en prikk/strek og forsøker å '
                    'frigi KEY/PTT. Uten bekreftelse blokkeres videre TX: koble til grensesnittet igjen og trykk Stop '
                    'for bare å prøve OFF. For store forsinkelser stopper meldingen fremfor å sende '
                    'innhentingsutbrudd. Kontroller kabling og tider på den faktiske radioen før konkurransebruk.</p>'),
        'index.html': ('MM-hjelp',
                       '<h1>MadModem-hjelp</h1><p>MadModem samler digitale moduser, lyd/CAT/PTT, FT4/FT8, '
                       'rotorstyring, radioteleskop, planlegger, loggbok og QSO-kart i ett '
                       "Qt-grensesnitt.</p><ul><li><a href='quickstart.html'>Hurtigstart</a></li><li><a "
                       "href='audio_cat_ptt.html'>Lyd, CAT og PTT</a></li><li><a href='waterfall.html'>Waterfall og "
                       "markører</a></li><li><a href='text_modes.html'>Tekstmoduser</a></li><li><a href='cw.html'>CW / "
                       "Morse</a></li><li><a href='ft8_ft4.html'>FT4 / FT8</a></li><li><a "
                       "href='rotator.html'>Rotor</a></li><li><a "
                       "href='radio_telescope.html'>Radioteleskop</a></li><li><a "
                       "href='scheduler.html'>Planlegger</a></li><li><a href='logbook_map.html'>Loggbok og "
                       "kart</a></li><li><a href='troubleshooting.html'>Feilsøking</a></li></ul>"),
        'quickstart.html': ('Hurtigstart',
                            '<h1>Hurtigstart</h1>\n<h2>Første økt</h2><ol><li>Installer riktig pakke eller pakk ut et portabelt arkiv. På Linux portabel starter du AppRun.</li><li>Angi kallesignal og lokator i Innstillinger → Bruker/QTH.</li><li>Velg lydinngang/-utgang, faktisk radiomodell og tilkobling i Audio / PTT / CAT. Test CAT-lesing, deretter PTT og lyd med egnet lav effekt.</li><li>Velg modus og start RX. Unngå klipping og still markøren. Synkroniser UTC-klokken for FT4/FT8.</li><li>Forbered og kontroller meldingen før TX. Stop avbryter TX og ventende starter.</li><li>Skimmer i CW eller RTTY overvåker flere signaler med Tekst eller CQ. Smalt radiofilter begrenser søkebåndet.</li><li>Ctrl+L åpner loggboken. Filtrer/velg for ADIF; velg konkurranseutgave og kontroller QSO-forhåndsvisning for Cabrillo.</li><li>Endre vindusstørrelse fra kanter og hjørner. Bevar settings.mad, ADIF-logger og opptak før en portabel kopi erstattes.</li></ol>\n<h2>Oppdateringer</h2><p>Ved oppstart ser MM etter stabile utgivelser fra l-papadopol/MM på GitHub. Hjelp-menyen har manuell kontroll og en bryter for oppstartskontrollen. Utkast, forhåndsutgivelser og like eller eldre versjoner ignoreres. Bekreft nedlastingen og deretter lukking av MM for å oppdatere. Stopp først TX og automatisk drift. Riktig pakke og SHA256SUMS.txt kreves. Administrerte installasjoner åpner sitt installasjonsprogram; lisens og systemtillatelse må fortsatt godkjennes. Portable kopier forblir portable: En full sikkerhetskopi beholdes ved siden av programmappen, innstillinger og loggbøker bevares, og MM starter på nytt etter en tidsbegrenset versjonskontroll. Hvis kontrollen feiler, gjenopprettes den forrige mappen. Behold sikkerhetskopien til oppdateringen er prøvd. Windows beholder den portable CPU-varianten; installasjonsprogrammet velger automatisk. Automatisk Linux-valg støtter bare Ubuntu 24.04 og Fedora 43. Fra kilderevisjon R4 godtas også automatiske tagger som build-0.6.4-N: slå av pre-release og aktiver Latest på GitHub. Taggen kan være uendret. Den offentlige versjonen må være høyere; en ny bygging av samme versjon utløser ingen oppdatering. Eldre klienter trenger en numerisk tagg eller én manuell installasjon.</p>')},
 'cs': {'waterfall.html': ('Vodopád a značky',
                           '<h1>Vodopád a značky</h1>\n'
                           '<p>Vodopád zobrazuje zvukové pásmo používané zvoleným režimem. Levým kliknutím na signál '
                           'přesunete značku RX; v FT4/FT8 pravým kliknutím značku TX. Popisky FT a RTTY nad spektrem '
                           'jsou volitelné.</p>\n'
                           '<h2>Přiblížení a posun</h2><p>Kolečko myši přibližuje kolem ukazatele. Shift+kolečko, '
                           'vodorovné kolečko nebo tažení prostředním tlačítkem posouvají výřez. Levý dvojklik obnoví '
                           'celé pásmo. Značky i překryvy zůstávají svázány se skutečnou zvukovou frekvencí.</p>\n'
                           '<h2>Skimmery CW a RTTY</h2><p>Text a značky CQ se ovládají v příslušném panelu Režim. Text '
                           'má samostatné svislé sloupce, CQ používá popisky. Blízké signály oddělte přiblížením. '
                           'Skimmer nahrazuje textovou stopu zvolené stanice RTTY. Zobrazení nespouští TX a neukládá '
                           'QSO.</p>\n'
                           '<p>Tažením vodorovného oddělovače nad vodopádem změníte jeho výšku. Vyšší zobrazení ukáže '
                           'více znaků v každém sloupci skimmeru; výška se ukládá. Celá stupnice 100–3000 Hz používá '
                           'značky 100, 400, 700, 1000, 1400, 1800, 2200, 2600 a 3000 Hz. Při přiblížení se zobrazují '
                           'zaokrouhlené frekvence na skutečných pozicích.</p>'),
        'text_modes.html': ('Textové režimy',
                            '<h1>Textové režimy</h1>\n'
                            '<h2>RTTY: zvolená stanice</h2><p>Zvolte předvolbu rychlosti/zdvihu a normální nebo '
                            'obrácenou polaritu, poté umístěte Mark/Space na signál. Terminál, AFC, makra a závodní '
                            'formulář patří této dvojici. Vlastní předvolbu použijte jen pro odlišné parametry. '
                            'Textová stopa zvolené stanice je volitelná.</p><h2>Pásmový skimmer RTTY</h2><p>Zapněte '
                            '<b>Skimmer</b> a vedle vyberte <b>Text</b> nebo <b>Pouze značky CQ</b>. <b>Kanály</b> '
                            'omezují současné přijímače na 2–16, výchozí hodnota je 12. Každá dvojice má vlastní stav '
                            'písmen/číslic Baudot a časování znaků. Všechny používají zvolenou rychlost, zdvih a '
                            'polaritu; smíšené formáty RTTY se nerozpoznávají automaticky.</p><p>Vyhledávání pokrývá '
                            'přijímané audio 100–3500 Hz a sleduje frekvenci dvojic při zachování zdvihu. Text běží '
                            'svisle; CQ vyžaduje dvě stejné značky v kontextu CQ. Sousední texty a stopy Mark/Space '
                            'zůstávají volné. <b>+N · zoom</b> znamená nedostatek místa. Filtr rádia, překrývající se '
                            'dvojice, QRM a chyby dekódování omezují výsledek. Pro více stanic použijte širší filtr '
                            'rádia.</p><p>Skimmer nevybírá protistanici, nevyplňuje ani neukládá QSO, nepohybuje '
                            'rotátorem a nespouští TX. Klikněte na dvojici a před makrem odpovědi zkontrolujte '
                            'terminál. Smazání RX, změna frekvence nebo formátu a chybějící audio resetují příslušné '
                            'sledování. Po místním TX se text skimmeru smaže. Vypnutí Skimmeru obnoví volitelnou stopu '
                            'zvolené stanice.</p><h2>Makra a závody</h2><p>Makra vodopádu fungují i mimo závod. V '
                            'závodním režimu vyberte závod a před odpovědí zkontrolujte vlastní výměnu. Před uložením '
                            'ověřte protistanici a přijatou výměnu.</p><h2>PSK, MFSK a Feld Hell</h2><p>Zvolte režim, '
                            'nalaďte značku a spusťte RX. Rychlost, filtr a AFC závisí na režimu. Makra používají '
                            'údaje stanice z Nastavení.</p>'),
        'scheduler.html': ('Plánovač',
                           '<h1>Plánovač</h1>\n'
                           '<p>Plánovač provádí přes CAT denní UTC program změn pásma a frekvence. Každý řádek určuje '
                           'čas, skupinu režimů a frekvenci; FT4/FT8 mohou použít standardní frekvenci zvoleného '
                           'pásma.</p>\n'
                           '<h2>Bezpečné přeladění</h2><p>Naplánovaná změna počká, dokud probíhá TX nebo FT QSO. Mění '
                           'jen frekvenci/pásmo rádia a nikdy nespouští vysílání. Je-li CAT vypnutý nebo odpojený, '
                           'událost se oznámí bez přeladění rádia.</p>\n'
                           '<p>Program se zapíná samostatně pro každou podporovanou skupinu režimů. Karta Režim '
                           'ukazuje stav i čekající změnu.</p>'),
        'troubleshooting.html': ('Řešení potíží',
                                 '<h1>Řešení potíží</h1>\n'
                                 '<h2>V příjmu se nic nedekóduje</h2><p>Ověřte, že RX běží, je zvolen správný zvukový '
                                 'vstup a úroveň je nad šumem bez přebuzení. Umístěte značku režimu na signál. FT4/FT8 '
                                 'navíc vyžadují přesné hodiny UTC.</p>\n'
                                 '<h2>Nefunguje CAT nebo změna pásma</h2><p>Testem čtení CAT zkontrolujte model '
                                 'Hamlib, port nebo síťovou adresu. Volba pásma FT naladí standardní frekvenci jen při '
                                 'připojeném CAT.</p>\n'
                                 '<h2>TX se nespustí</h2><p>V Nastavení → Uživatel/QTH zadejte platnou značku a '
                                 'lokátor. Potom ověřte zvukový výstup TX, metodu PTT a datové směrování rádia. Běhový '
                                 'protokol uvádí důvod blokování FT vysílání.</p>\n'
                                 '<h2>Rotátor se nepohybuje</h2><p>Použijte připojení oddělené od CAT rádia, ověřte '
                                 'mechanické limity a kontrolky MOV/RDY. Nikdy neobcházejte hlášený limit ani nouzové '
                                 'zastavení.</p>'),
        'rotator.html': ('Rotátor',
                         '<h1>Rotátor</h1>\n'
                         '<p>Ovládání rotátoru je nezávislé na CAT rádia. Rotátor 1/2/3 mají vlastní připojení Hamlib, '
                         'mechanickou geometrii, limity, parkovací polohu a přiřazená pásma.</p>\n'
                         '<h2>Směrování</h2><p>Zadejte lokátor Maidenhead, zemi/DXCC nebo prefix pro výpočet azimutu a '
                         'vzdálenosti z vašeho QTH. Ruční azimut/elevace, sledování QSO a Měsíce/EME používají aktivní '
                         'profil.</p>\n'
                         '<h2>Geometrie a kalibrace</h2><p>Zvolte skutečnou stupnici: 360° doraz na severu nebo jihu, '
                         'překryv Yaesu 450° nebo vlastní rozsah. Automatická kalibrace aktualizuje naměřenou '
                         'rychlost. Automatické hledání maxima zůstává v nastaveném rozsahu AZ/EL a během TX se '
                         'pozastaví.</p>\n'
                         '<h2>Sledování maxima signálu</h2><p>Při aktivním sledování QSO může řádek pásma se zapnutým '
                         '<strong>Auto peak</strong> zpřesnit geometrický směr podle skutečně přijímaného signálu. '
                         'MadModem používá diskrétní a časově omezené sondy, nikoli nepřetržitý kuželový pohyb: '
                         'nejvýše 5 měření pro pouze azimutální rotátor nebo 7 pro Alt-Az, s odstupem alespoň 90 '
                         'sekund mezi cykly. Pattern search je doporučená výchozí volba s nízkým opotřebením; Golden '
                         'section je pouze pro azimutální systémy a Nelder-Mead pouze pro Alt-Az. Je vyžadována platná '
                         'QSO volací značka a lokátor Maidenhead. Hledání se zastaví před místním TX a po uvolnění PTT '
                         'se vrátí k logickému cíli QSO.</p>\n'
                         '<h2>Stav a bezpečnost</h2><p>MOV znamená pohyb; RDY znamená připojeno a zastaveno. Navigační '
                         'koule ukazuje aktuální směr, cíl TG a mechanický překryv. Před automatickým pohybem ověřte '
                         'limity, kroucení kabelů a dostupné zastavení.</p>\n'
                         '<h2>Ruční řízení a paměti</h2><p>Výchozí je ruční ovládání. Zadejte azimut/elevaci do polí '
                         'nebo posuvníky, ověřte cíl a stiskněte Jet. Názvy a úhly čtyř pamětí lze upravit přímo bez '
                         'pohybu antény. Vyvolejte uloženou polohu a stisknutím Jet rotátor přesuňte. Pro automatické '
                         'směrování výslovně zapněte sledování QSO; geometrický směr nemusí dávat nejsilnější signál. '
                         'Vyberte standardní rychlost sériové linky odpovídající řídicí jednotce.</p>'),
        'logbook_map.html': ('Deník a mapa',
                             '<h1>Deník a mapa</h1>\n'
                             '<p>Deník ADIF shromažďuje spojení ze všech režimů s QSO. Vyhledávejte a filtrujte podle '
                             'značky, pásma, režimu, lokátoru nebo intervalu UTC a exportujte všechny výsledky či '
                             'pouze vybrané záznamy.</p>\n'
                             '<p><strong>Odesílání QSO přes UDP:</strong> v Nastavení → Deník povolte odesílání na UDP '
                             'server a nastavte cílovou adresu a port (výchozí 127.0.0.1:2237). Po úspěšném přidání '
                             'QSO do místního deníku ADIF odešle MadModem UDP zprávu Logged ADIF kompatibilní s '
                             'WSJT-X/JTDX. Chyba UDP nikdy nezruší místně uložený záznam.</p>\n'
                             '<p>Mapa QSO může zobrazit online nebo místní podklad, mřížku Maidenhead, stanice a trasy '
                             'z vašeho QTH. Jediné tlačítko Vrstvy volí viditelné prvky. Vybraný lokátor lze použít i '
                             'jako cíl rotátoru.</p>\n'
                             '<h2>Export výběru nebo závodu</h2><p>Otevřete deník pomocí Ctrl+L nebo z panelu FT. '
                             'Filtrujte tabulku, označte požadované řádky a exportujte výběr jako ADIF. '
                             'Filtrované/všechny volte jen záměrně. Pro Cabrillo zvolte závodní export a ročník podle '
                             'názvu a data. Seznam vzniká z rozpoznaných QSO; relace stejného ročníku se spojí. Ověřte '
                             'náhled, vylučte nechtěné řádky a před uložením opravte chybějící výměny nebo '
                             'nejednoznačná přiřazení. Závod, datum, režim a výměna musejí být správné; export si '
                             'údaje nevymýšlí.</p>\n'
                             '<p>Podtržení rozpoznává formát volací značky; barvy vycházejí z místního deníku, nikoli '
                             'z ověření QRZ. Vyberte značku v textu RX nebo formuláři QSO a zobrazí se v panelu QRZ '
                             'vpravo dole. Otevřete přímo stránku QRZ nebo připojte účet s přístupem QRZ XML pro údaje '
                             'stanice. Ukládá se pouze uživatelské jméno; heslo a relace zůstávají v paměti do '
                             'ukončení MM. Vyhledávání běží asynchronně s desetiminutovou mezipamětí. Údaje QRZ '
                             'nepotvrzují správnost dekódování ani aktuální polohu a nikdy nepřepisují QSO ani '
                             'nepohybují rotátorem.</p>'),
        'audio_cat_ptt.html': ('Audio, CAT a PTT',
                               '<h1>Audio, CAT a PTT</h1>\n'
                               '\n'
                               '<h2>Audio, CAT a PTT</h2><p>Karta Audio / PTT / CAT obsahuje audio zařízení, metodu '
                               'PTT, CAT polling, model Hamlib a bezpečné testy. Test CAT čte frekvenci a nikdy '
                               'neklíčuje PTT.</p>\n'
                               '<h2>Provoz Split FT4/FT8</h2><p>V nastavení Radio/CAT jsou volby <b>Žádný</b>, '
                               '<b>Rig</b> a <b>Fake It</b>. Rig používá nativní split transceiveru přes Hamlib, který '
                               'řeší fyzické mapování VFO/bank; Fake It před TX dočasně přeladí aktuální VFO a po PTT '
                               'jej obnoví. Obě možnosti vyžadují CAT a udržují generované FT TX audio mezi 1500 a '
                               '2000 Hz posunem ladění v krocích 500 Hz.</p>\n'
                               '<h2>Porty a filtry rádia</h2><p>Vyberte správného výrobce a model Hamlib, potom port '
                               'CAT a standardní rychlost shodnou s rádiem. Port lze i zadat. CAT PTT používá toto '
                               'spojení; samostatný PTT port je pro RTS/DTR, nikoli číslo CAT modelu. Neotevírejte '
                               'stejný port nezávisle pro CAT a sériové PTT. Před TX otestujte čtení CAT. Hlášený '
                               'režim a šířka filtru pomáhají zobrazení, ale neobnoví odfiltrované audio. AFSK audio '
                               'TX a hardwarové klíčování FSK/CW jsou různé cesty: ověřte datový vstup a směrování '
                               'zvuku.</p>'),
        'radio_telescope.html': ('Radioteleskop',
                                 '<h1>Radioteleskop</h1><p>Radioteleskop je pouze přijímací režim, který mapuje '
                                 'relativní výkon rádiového šumu na viditelné Alt-Az obloze. Ovládá nakonfigurovaný '
                                 'rotátor a ukládá jednu integrovanou hodnotu pro každou šestiúhelníkovou buňku '
                                 'dimenzovanou podle šířky svazku antény.</p>\n'
                                 '<h2>Před skenováním</h2><ol><li>Nakonfigurujte a otestujte profil Alt-Az rotátoru, '
                                 'limity, klidovou polohu a nouzové zastavení.</li><li>Do profilu rotátoru zadejte '
                                 'šířku svazku antény; určuje velikost šestiúhelníkových buněk.</li><li>Zvolte dolní a '
                                 'horní zvukovou frekvenci, dobu ustálení a dobu integrace.</li><li>Ověřte přijímač, '
                                 'zvukový vstup a zvolené pásmo.</li></ol>\n'
                                 '<h2>Průběh skenování</h2><p>Spustit skenování nejprve v případě potřeby vrátí anténu '
                                 'do požadované počáteční polohy. Řízení zamíří do středu každé buňky, počká na '
                                 'mechanické ustálení, integruje zvolené zvukové pásmo a uloží výsledek. Chování na '
                                 'koncích, změna směru a návrat do polohy před skenem závisí na aktivním profilu '
                                 'rotátoru a nastavení skenu.</p>\n'
                                 '<h2>Mapa a data</h2><p>Živá mapa používá poloprůhledné sousední šestiúhelníky nad '
                                 'stupňovou mřížkou. Hodnoty jsou pro barevnou mapu normalizovány logaritmicky. Seznam '
                                 'vzorků a export CSV slouží k numerické analýze; Obnovit mapu smaže data aktuálního '
                                 'skenu.</p>\n'
                                 '<h2>Bezpečnost</h2><p>Režim nevysílá, ale může automaticky pohybovat velkým anténním '
                                 'systémem. Sken nikdy nespouštějte před kontrolou limitů azimutu/elevace, kroucení '
                                 'kabelů, překážek a dostupného způsobu zastavení. Bez připojeného rotátoru musí '
                                 'MadModem stav oznámit, nikoli předstírat fyzické skenování.</p>'),
        'ft8_ft4.html': ('FT4 / FT8',
                         '<h1>FT4 / FT8</h1>\n'
                         '<p>Výběrem pásma naladíte rádio přes CAT na standardní frekvenci FT. Zelená značí RX a '
                         'červená TX ve waterfallu; dvojklikem na dekódování vyberete protistanici a připravíte '
                         'posloupnost zpráv.</p>\n'
                         '<h2>Časování QSO</h2><p>Během aktivního QSO dekódují FT8 i FT4 nejprve omezenou skupinu '
                         'kolem zvukové frekvence protistanice. Odpověď s oběma značkami tak může dorazit do '
                         'sekvenceru před dokončením zbytku pásma. Při neúspěchu pokračuje běžné širokopásmové '
                         'dekódování.</p>\n'
                         '<h2>Stav sekvence</h2><p>Hodiny zobrazují aktuální periodu a čas do další TX. Kompaktní '
                         'banner rozlišuje RX, čekání na slot, další naplánovanou TX a právě probíhající '
                         'vysílání.</p>\n'
                         '<h2>Stanice a diagnostika</h2><p>Před vysíláním nastavte platnou značku a lokátor v '
                         'Nastavení → Uživatel/QTH. Běhový protokol slouží k diagnostice slotu, dekodéru, CAT a PTT. '
                         'Analyzovat WAV dekóduje nahrávku bez aktivace PTT nebo plánovače TX.</p>\n'
                         '<h2>Provoz Split</h2><p>Při zapnutém CAT udržuje Split tón TX zvukové karty v čistém rozsahu '
                         '1500–2000 Hz a současně zachovává RF frekvenci vybranou červeným značkovačem TX. Například '
                         'značka 900 Hz se změní na audio 1900 Hz s posunem CAT −1000 Hz; 2300 Hz se změní na 1800 Hz '
                         's posunem +500 Hz. <b>Rig</b> používá nativní split transceiveru přes Hamlib, který řeší '
                         'fyzické mapování VFO/bank; <b>Fake It</b> přelaďuje aktuální VFO při každém přechodu TX/RX. '
                         'Pokud CAT transakce selže, TX se zruší bez tichého fallbacku.</p>\n'
                         '<h2>CQ a deník</h2><p>Volba cíle CQ připraví všeobecnou nebo směrovanou výzvu, například DX, '
                         'USA či JA. Před TX zkontrolujte zprávu. Otevřít deník v panelu FT nebo Ctrl+L zobrazí '
                         'uložená spojení. Čekající zpráva nedokazuje odvysílaný zvuk: při vynechání periody ověřte '
                         'stav TX a běhový protokol. Stop zruší TX i čekající spuštění.</p>'),
        'cw.html': ('CW / Morse',
                    '<h1>CW / Morse</h1>\n'
                    '<h2>Dva zvolené přijímače</h2><p>Levým kliknutím na vodopád vyberete zelený RX A, pravým zapnete '
                    'nebo přeladíte modrý RX B. Každý má vlastní text, mazání, automatické/ruční WPM, AFC a filtr. '
                    'Auto WPM zjistí rychlost; ruční WPM použijte při známé rychlosti. Příliš úzký nebo posunutý filtr '
                    'může odstranit informace klíčování.</p>\n'
                    '<h2>Pásmový skimmer</h2><p>V panelu CW zapněte <b>Skimmer</b> a vedle zvolte <b>Text</b> nebo '
                    '<b>Pouze značky CQ</b>. Dekóduje se až 16 nezávislých nosných mezi 100 a 3500 Hz v přijímaném '
                    'audiu, každá s vlastním automatickým sledováním časování a frekvence. RX A/B zůstávají '
                    'dostupné.</p><p>Text běží svisle vedle nosné, nejnovější znak je dole. Sloupce se vyhýbají '
                    'sousedním stopám a textům. <b>+N · zoom</b> označuje skryté sloupce při nedostatku místa: '
                    'přibližte příslušné signály. Zobrazení CQ vyžaduje dvě stejné značky v kontextu CQ; samotná '
                    'odpověď není CQ. Popisek není ověřený záznam QSO.</p>\n'
                    '<h2>Rádio, TX a diagnostika</h2><p>Skimmer vidí pouze zvuk propuštěný rádiem. CW filtr 250 Hz '
                    'neposkytne celé pásmo 3 kHz. Pro více signálů použijte širší příjem, pro obtížnou stanici úzký '
                    'filtr. USB-D a CW mohou mít různé filtry a směrování zvuku. Před porovnáním citlivosti vystřeďte '
                    'signál ve skutečném filtru.</p><p>Šest maker používá běžné texty nebo aktivní CW závodní profil. '
                    'Při CW audio TX zvýraznění znaku sleduje přehrávání. Diagnostika pozoruje zvolený přijímač bez '
                    'změny rozhodování. Soubor → Spustit záznam RX audia (Ctrl+Shift+R) ukládá normalizovaný mono '
                    'vstup. Šum, úniky a překrývající se signály mohou stále způsobit chyby.</p>\n'
                    '<p>Pásmový skimmer běží v samostatném vlákně s omezenou zvukovou frontou. Kapacita se '
                    'přizpůsobuje od 2 do 16 přijímačů, aby zůstala rezerva výkonu. Přetížení zahodí pouze historii '
                    'skimmeru, nikdy historii RX A/B. Stav CW ukazuje aktuální limit kanálů a počet přetečení fronty '
                    'skimmeru.</p>\n'
                    '<p>Otevřete Vysílání CW v panelu režimu CW. Zvukový tón přes SSB/Data používá dosavadní zvukovou '
                    'metodu; Sériové KEY (RTS/DTR) používá rozhraní připojené ke vstupu CW klíče. Vyberte skutečný '
                    'port COM a linku KEY, nastavte rádio na CW a bez linky PTT zapněte BK-IN. Druhá linka stejného '
                    'portu může poskytovat PTT s nastavitelným předstihem/doběhem; KEY a PTT musí být různé. Sériové '
                    'KEY neposílá zvuk TX a obchází přepínání režimu CAT zvukového CW, takže rádio nepřepne do USB-D. '
                    'WPM, text a soutěžní makra jsou společné; zvýraznění znaku sleduje impulzy KEY. USB a systém '
                    'nezaručují plné QSK ani přesnost hardwarového klíčovače.</p>\n'
                    '<p>Samostatný port KEY zachová CAT. Pro sdílení sériového portu CAT nastavte řízení toku CAT '
                    'Žádné a DTR i RTS na OFF v Audio/PTT/CAT. MM zavře CAT během zprávy a obnoví ho po uzavření portu '
                    'KEY. Stop přeruší čekání tečky/čárky a zkusí uvolnit KEY/PTT. Bez potvrzení se další TX blokuje: '
                    'připojte rozhraní znovu a stiskněte Stop pro opakování pouze OFF. Nadměrné zpoždění zastaví '
                    'zprávu místo doháněcích dávek. Před soutěží ověřte zapojení a časování na skutečném rádiu.</p>'),
        'index.html': ('Nápověda MM',
                       '<h1>Nápověda MadModem</h1><p>MadModem spojuje digitální režimy, audio/CAT/PTT, FT4/FT8, '
                       'ovládání rotátoru, radioteleskop, plánovač, deník a mapu QSO v jediném rozhraní '
                       "Qt.</p><ul><li><a href='quickstart.html'>Rychlý start</a></li><li><a "
                       "href='audio_cat_ptt.html'>Audio, CAT a PTT</a></li><li><a href='waterfall.html'>Waterfall a "
                       "markery</a></li><li><a href='text_modes.html'>Textové režimy</a></li><li><a href='cw.html'>CW "
                       "/ Morse</a></li><li><a href='ft8_ft4.html'>FT4 / FT8</a></li><li><a "
                       "href='rotator.html'>Rotátor</a></li><li><a "
                       "href='radio_telescope.html'>Radioteleskop</a></li><li><a "
                       "href='scheduler.html'>Plánovač</a></li><li><a href='logbook_map.html'>Deník a "
                       "mapa</a></li><li><a href='troubleshooting.html'>Řešení potíží</a></li></ul>"),
        'quickstart.html': ('Rychlý start',
                            '<h1>Rychlý start</h1>\n<h2>První provoz</h2><ol><li>Nainstalujte balíček pro svůj systém nebo rozbalte přenosný archiv. V Linuxu přenosnou verzi spusťte přes AppRun.</li><li>V Nastavení → Uživatel/QTH zadejte značku a lokátor.</li><li>V Audio / PTT / CAT zvolte vstup/výstup, skutečný model a spojení. Otestujte čtení CAT, potom PTT a audio s vhodným nízkým výkonem.</li><li>Zvolte režim a spusťte RX. Nastavte úroveň bez přebuzení a nalaďte značku. Pro FT4/FT8 synchronizujte hodiny UTC.</li><li>Před TX připravte a ověřte zprávu. Stop zruší TX i čekající spuštění.</li><li>Skimmer v CW či RTTY sleduje více signálů se zobrazením Text nebo CQ. Úzký filtr rádia omezuje prohledávané pásmo.</li><li>Ctrl+L otevře deník. Pro ADIF filtrujte/vyberte záznamy; pro Cabrillo zvolte ročník závodu a zkontrolujte náhled QSO.</li><li>Okna měňte tažením okrajů a rohů. Před nahrazením přenosné kopie uchovejte settings.mad, deníky ADIF a nahrávky.</li></ol>\n<h2>Aktualizace</h2><p>Při spuštění MM kontroluje stabilní vydání l-papadopol/MM na GitHubu. Nabídka Nápověda umožňuje ruční kontrolu a vypnutí kontroly při spuštění. Koncepty, předběžné verze a stejné nebo starší verze se ignorují. Potvrďte stažení a pak zavření MM pro instalaci. Nejprve zastavte TX a automatický provoz. Je nutný odpovídající balíček a SHA256SUMS.txt. Spravovaná instalace otevře svůj instalátor; nadále platí potvrzení licence a oprávnění systému. Přenosná kopie zůstane přenosná: Vedle složky programu se uloží úplná záloha, nastavení a deníky zůstanou zachovány a MM se spustí po časově omezené kontrole verze. Při selhání kontroly se obnoví předchozí složka. Zálohu ponechte do ověření aktualizace. Windows zachová variantu CPU přenosné kopie; instalátor ji vybírá automaticky. Automatický výběr pro Linux podporuje pouze Ubuntu 24.04 a Fedoru 43. Od revize zdrojů R4 se přijímají i automatické tagy jako build-0.6.4-N: na GitHubu vypněte pre-release a zapněte Latest. Tag může zůstat stejný. Veřejná verze musí být vyšší; další sestavení stejné verze aktualizaci nespustí. Starší klienti potřebují číselný tag nebo první ruční instalaci.</p>')}}


for _lang, _body in CW_NEURAL_HELP.items():
    _title, _original = PAGES[_lang]['cw.html']
    PAGES[_lang]['cw.html'] = (_title, _body + _original)


from ft_drift_qrz_help import ACCOUNT as QRZ_ACCOUNT_HELP, DRIFT as FT_DRIFT_HELP
for _lang, _body in QRZ_ACCOUNT_HELP.items():
    _title, _original = PAGES[_lang]['logbook_map.html']
    _patterns = {
        'en': r'Only the username.*?MM closes\.',
        'it': r'Si salva solo.*?MM\.',
        'fr': r'Seul le nom.*?MM\.',
        'de': r'Nur der Benutzername.*?Arbeitsspeicher\.',
        'no': r'Bare brukernavnet.*?lukkes\.',
        'cs': r'Ukládá se pouze.*?MM\.',
    }
    _updated, _count = re.subn(_patterns[_lang], _body, _original)
    if _count != 1:
        raise RuntimeError(f'QRZ paragraph changed: {_lang}')
    PAGES[_lang]['logbook_map.html'] = (_title, _updated)
LOGBOOK_WORKFLOW_HELP = {
    'it': '<h2>Consultare e correggere i QSO</h2>\n<p>Apri il registro con Ctrl+L o con Apri logbook nel pannello FT. Il registro può restare aperto mentre usi MadModem. Premi Ctrl+F per cercare e F2 o doppio clic su una riga per modificare il QSO. Usa Nuovo QSO per inserire un collegamento manualmente. In Vista puoi scegliere le colonne o rileggere il file ADIF. Il menu contestuale consente di copiare, esportare o eliminare le righe selezionate.</p>\n<h2>Importare ed esportare</h2>\n<p>Importa ADIF aggiunge i QSO di un altro registro e conta i record identici saltati. Accanto a Esporta scegli QSO filtrati, QSO selezionati o Registro completo. Il menu contiene ADIF, CSV, copia, stampa e PDF. Per Cabrillo contest scegli l’edizione per nome e date, controlla l’anteprima ed escludi le righe indesiderate o con dati mancanti.</p>',
    'en': '<h2>Review and export QSOs</h2><p>Open the logbook with Ctrl+L or the FT panel button. It can stay open while you operate. Use Ctrl+F for search and F2 or double-click to edit a QSO. New QSO opens a manual entry form. Use View to choose columns or reload the active ADIF. Right-click the table to copy, export or delete selected QSOs. Import ADIF merges records and reports identical records skipped. Choose the output scope next to Export for ADIF, CSV, copy, print and reports. Cabrillo has its own contest-edition selection and preview.</p>',
    'fr': '<h2>Consulter et exporter les QSO</h2><p>Ouvrez le journal avec Ctrl+L ou depuis le panneau FT et gardez-le ouvert pendant le trafic. Utilisez Ctrl+F pour rechercher, puis F2 ou un double clic pour modifier un QSO. Nouveau QSO ouvre la saisie manuelle. Dans Affichage, choisissez les colonnes ou rechargez l’ADIF actif. Importer ADIF ajoute les QSO et signale les doublons identiques ignorés. À côté d’Exporter, choisissez les QSO filtrés, les QSO sélectionnés ou le journal complet. Cabrillo permet de choisir une édition et de vérifier les QSO dans l’aperçu.</p>',
    'de': '<h2>QSOs ansehen und exportieren</h2><p>Öffnen Sie das Logbuch mit Strg+L oder im FT-Feld und lassen Sie es beim Funkbetrieb geöffnet. Strg+F startet die Suche, F2 oder ein Doppelklick öffnet den QSO-Editor. Neues QSO startet die manuelle Erfassung. Unter Ansicht können Sie die Spalten wählen oder die aktive ADIF-Datei neu laden. ADIF importieren fügt QSOs hinzu und meldet übersprungene identische Einträge. Neben Export wählen Sie gefilterte QSOs, die Auswahl oder das gesamte Logbuch. Cabrillo öffnet die Auswahl der Contest-Ausgabe und eine Vorschau.</p>',
    'no': '<h2>Gjennomgå og eksporter QSO-er</h2><p>Åpne loggboken med Ctrl+L eller fra FT-panelet og behold den åpen under bruk. Bruk Ctrl+F for å søke og F2 eller dobbeltklikk for å redigere en QSO. Nytt QSO åpner manuell registrering. Under Visning velger du kolonner eller laster aktiv ADIF på nytt. Importer ADIF legger til QSO-er og viser hvor mange identiske poster som ble hoppet over. Ved siden av Eksporter velger du filtrerte QSO-er, valgte QSO-er eller hele loggboken. Cabrillo har eget valg av konkurranseutgave og forhåndsvisning.</p>',
    'cs': '<h2>Prohlížení a export QSO</h2><p>Deník otevřete z panelu FT nebo zkratkou Ctrl+L a při provozu jej můžete nechat otevřený. Ctrl+F vyhledává, F2 nebo dvojklik otevře úpravu QSO. Nové QSO umožňuje ruční zápis. V nabídce Zobrazení zvolíte sloupce nebo znovu načtete aktivní ADIF. Import ADIF přidá QSO a uvede počet přeskočených shodných záznamů. U tlačítka Export vyberte filtrovaná QSO, vybraná QSO nebo celý deník. Cabrillo nabízí výběr ročníku závodu a náhled.</p>',
}

for _lang, _section in LOGBOOK_WORKFLOW_HELP.items():
    _title, _body = PAGES[_lang]['logbook_map.html']
    _start = _body.index('<h2>')
    _end = _body.index('</p>', _start) + len('</p>')
    PAGES[_lang]['logbook_map.html'] = (_title, _body[:_start] + _section + _body[_end:])

for _lang, _body in FT_DRIFT_HELP.items():
    _title, _original = PAGES[_lang]['ft8_ft4.html']
    PAGES[_lang]['ft8_ft4.html'] = (_title, _original + '\n<p>' + _body + '</p>')

from published_updates_help import TEXT as PUBLISHED_UPDATE_HELP
for _lang, _body in PUBLISHED_UPDATE_HELP.items():
    _title, _original = PAGES[_lang]['quickstart.html']
    _at = _original.rfind('<h2>')
    _heading_end = _original.index('</h2>', _at) + len('</h2>')
    PAGES[_lang]['quickstart.html'] = (_title, _original[:_heading_end] + '<p>' + _body + '</p>')

from incremental_rx_help import TEXT as INCREMENTAL_RX_HELP
for _lang, (_heading, _body) in INCREMENTAL_RX_HELP.items():
    _title, _original = PAGES[_lang]['ft8_ft4.html']
    PAGES[_lang]['ft8_ft4.html'] = (_title, _original + '\n<h2>' + _heading + '</h2><p>' + _body + '</p>')

from ft_cq_worklist_i18n import KEYS as FT_CQ_WORKLIST_HELP
for _lang in LANGUAGE_NAMES:
    _title, _original = PAGES[_lang]['ft8_ft4.html']
    PAGES[_lang]['ft8_ft4.html'] = (_title, _original + '\n<h2>' + FT_CQ_WORKLIST_HELP['ft_cq_list_title'][_lang] + '</h2><p>' + FT_CQ_WORKLIST_HELP['ft_cq_list_help'][_lang] + '</p>')

from ft_gpu_decode_help import GPU_DECODE
for _lang, _body in GPU_DECODE.items():
    _title, _original = PAGES[_lang]['ft8_ft4.html']
    PAGES[_lang]['ft8_ft4.html'] = (_title, _original + '\n<h2>FT8 / FT4 GPU</h2><p>' + _body + '</p>')

from ft_caller_queue_i18n import HELP as FT_CALLER_HELP, KEYS as FT_CALLER_KEYS
for _lang, _body in FT_CALLER_HELP.items():
    _title, _original = PAGES[_lang]['ft8_ft4.html']
    PAGES[_lang]['ft8_ft4.html'] = (_title, _original + '\n<h2>' + FT_CALLER_KEYS['ft_callers_title'][_lang] + '</h2><p>' + _body + '</p>')

from sstv_editor_i18n import HELP as SSTV_EDITOR_HELP
for _lang, (_heading, _body) in SSTV_EDITOR_HELP.items():
    _title, _original = PAGES[_lang]['text_modes.html']
    PAGES[_lang]['text_modes.html'] = (_title, _original + '\n<h2 id="sstv-editor">' + _heading + '</h2><p>' + _body + '</p>')

from sstv_adjustment_i18n import HELP as SSTV_ADJUSTMENT_HELP
for _lang, (_heading, _body) in SSTV_ADJUSTMENT_HELP.items():
    _title, _original = PAGES[_lang]['text_modes.html']
    PAGES[_lang]['text_modes.html'] = (_title, _original + '\n<h2 id="sstv-adjustments">' + _heading + '</h2><p>' + _body + '</p>')

from sstv_archive_i18n import HELP as SSTV_ARCHIVE_HELP
for _lang, (_heading, _body) in SSTV_ARCHIVE_HELP.items():
    _title, _original = PAGES[_lang]['text_modes.html']
    PAGES[_lang]['text_modes.html'] = (_title, _original + '\n<h2 id="sstv-auto-save">' + _heading + '</h2><p>' + _body + '</p>')

from session_diagnostics_i18n import HELP as SESSION_DIAGNOSTICS_HELP
for _lang, (_heading, _body) in SESSION_DIAGNOSTICS_HELP.items():
    _title, _original = PAGES[_lang]['troubleshooting.html']
    PAGES[_lang]['troubleshooting.html'] = (_title, _original + '\n<h2 id="session-diagnostics">' + _heading + '</h2><p>' + _body + '</p>')

from ft_automation_help import TEXT as FT_AUTOMATION_HELP
for _lang, (_heading, _body) in FT_AUTOMATION_HELP.items():
    _title, _original = PAGES[_lang]['ft8_ft4.html']
    PAGES[_lang]['ft8_ft4.html'] = (_title, _original + '\n<h2 id="automation-log">' + _heading + '</h2><p>' + _body + '</p>')

def main() -> int:
    for lang, pages in PAGES.items():
        for filename, (title, body) in pages.items():
            path = HELP / lang / filename
            old = path.read_text(encoding="utf-8")
            nav_match = re.search(r"<div class='nav'>.*?</div>", old, re.DOTALL)
            if nav_match is None:
                raise RuntimeError(f"missing navigation in {path}")
            nav = nav_match.group(0)
            page = (
                f"<!DOCTYPE html><html lang='{lang}'><head><meta charset='utf-8'>"
                f"<title>{title}</title><link rel='stylesheet' href='../style.css'></head><body>\n"
                f"{nav}\n{body}\n"
                f"<div class='footer'>MadModem {VERSION} — Qt Help — {LANGUAGE_NAMES[lang]}</div>\n"
                "</body></html>\n"
            )
            path.write_text(page, encoding="utf-8", newline="\n")
    print(f"Updated {sum(len(pages) for pages in PAGES.values())} reviewed help pages.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
