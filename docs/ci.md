# CI

Several jobs in `.github/workflows/ci.yml`, and they are not all tests. `Package the Windows build` builds the Flutter bundle, photographs every face of the card, builds the Inno Setup installer from that bundle and uploads it as the `gexonet-installer` artifact; `windows-firewall` and the idle-cost job measure the running app; the rest are the build and the tests. Nothing in the workflow publishes anything: a tag, a release and a published asset are a person's act, not the pipeline's.

| Job | What it proves |
| --- | --- |
| `linux-tests` | The measurement logic, the storage layer and the C ABI build and pass on gcc |
| `windows-tests` | The same three suites build under MSVC and pass on Windows, which is the first real compile of the Windows layer (ETW consumer, adapter sampler, process map) |
| `windows-gate` | The measurement gate: a fixed 100 MB download is timed while `gx_probe` samples, then `tools/check_gate.py` compares the numbers |
| `windows-idle-cost` | What the app costs while doing nothing: ten minutes of samples of every GexoNet process, printed as mean and peak CPU and working set, and uploaded as `gx-idle-cost` |
| `windows-package` | The rectangle itself: the Release bundle is built, launched, and every face of the card photographed and tied to the line the card writes about what it drew; then the Inno Setup installer is built from that same bundle and uploaded as `gexonet-installer`. The installer steps run with `if: always()`, so a crash in a photograph still leaves a build someone can install |
| `windows-firewall` | A real rule applied, listed, removed and listed again empty, through the same code path the app uses |

## The idle cost

"Better performance" is not a claim until it has a number, and the number that
matters is on a real Windows machine over minutes rather than seconds. The job
starts the built app, lets it settle for thirty seconds, then samples every
process it runs every five seconds for ten minutes. It fails when the app is not
running at any sample, so a green run always means a real measurement rather
than a sampler that measured nothing.

Two things it does not measure, and both are stated rather than implied: a
window nobody is looking at (a hosted runner has no desktop session a person
would recognise, so the app's window is not drawn the way it is on his machine),
and the cost of the tray icon's shell interaction. What it does measure is the
cost of the timers, the ETW consumer, the database and the process snapshot -
which is where the idle work is.

## The gate, in the plan's terms

The plan asks for a 1 GB download within 2% of the adapter delta, zero lost events at 100 Mbps for 30 minutes, and CPU and working set figures. What a hosted runner can do honestly is the same shape at a smaller size: 100 MB instead of 1 GB, and a window of about 75 seconds instead of 30 minutes. A shared runner does not hold a steady 100 Mbps, so the sustained-rate part still needs a real machine; the accuracy and the loss counters do not.

`check_gate.py` fails on any of:

- the downloader's attributed bytes off the payload size by more than 2%
- an adapter delta smaller than the attributed total, which cannot happen
- any lost ETW event
- any data event that failed to decode

## Reading a failure

`ETW session did not start: ...` means the runner could not start a kernel session, usually because the process was not elevated. That is a fact about the runner, not about the code, and the script says so instead of reporting a pass. If it happens, the gate numbers move to a real Windows machine and everything else in CI still counts.

## First real run, 11 Dec 2026

Hosted `windows-latest` runner, public repository, free minutes.

```
window                          90.4 s
etw events                      3,745
attributed down                 50.3 MB
lost events                     0
decode failures                 0
zero-byte transfers skipped     3
download                        50,000,000 bytes from speed.cloudflare.com
attributed to the downloader    50,075,847 bytes
accuracy                        0.15%, inside the 2% gate
adapter rx in the same window   253.0 MB (the runner's own traffic)
probe CPU                       46 ms
probe working set               7,312 KB
```

The ETW session starts on a hosted runner, so the kernel session does not need a
machine of the user's. What still does: a sustained 100 Mbps for 30 minutes and
the 1 GB payload at that volume, because a shared runner does not hold a rate.

Open defect from this run: the download process was reported with an empty name.
`curl.exe` carries no version resource, and the process had already exited by
the time the name was looked up. The fix is a fallback to the image file name
plus a lookup retry, both already in the plan's process-mapping section.

## The M1 gate measures a download that may be cut short

`curl` gets 60 seconds per candidate host. On a busy runner the 50 MB payload
does not arrive in that time, and curl exits 28 with the bytes it did get. That
is still a measurement: `tools/check_gate.py` compares the downloader's
attributed bytes against the bytes curl reported, so a short download is checked
just as strictly as a full one. The measurement step therefore records curl's
exit code and ends with `exit 0`; the verdict comes from the check step, which
fails when the numbers are wrong.

The first run to hit this (c3146bd, 12 Dec 2026) went red on a step that had
produced a complete report: 43,067,649 bytes downloaded, 43,192,492 attributed,
0 lost, 0 decode failures. The gate never ran.

## Rules that keep a check honest

**An `.arb` change regenerates the localizations and the affected goldens in the same commit.**
`app/lib/l10n/app_localizations_*.dart` are generated from the `.arb` files and committed,
so a commit that edits the words and not the generated files leaves every local check
reading the previous version of the app while CI regenerates them on the way to building.
That is exactly how `strip_ar.png` came to disagree with the runner: same place, same
size, same face, different words, and the local run passed because it drew the old string.

**A check that reads a generated file proves what the generated file says.**
The same shape appears wherever a generated artifact is committed: the check and the
generator agree with each other and neither agrees with the source. When a generated file
is part of the product, the source and the generated copy change together or the check is
measuring history.

**A frame the runner drew when a golden disagreed is kept.**
`app/test/failures/` is uploaded as `gx-golden-failures` on every run. A percentage is not
a description: the bounding box of the differing pixels and how many separate regions there
are says whether it is a font metric, anti-aliasing, or something else being drawn.

**A control that cannot fail is not a check.**
Every script in `tools/` that a job runs exits 0 measured-and-clean, 1 measured-and-wrong,
and 2 could-not-measure, each with its own line. A step that reports a finding it did not
make is worse than no step.
**A check that measures something the app writes waits for it to be written.**
The packaging probe read the dashboard's published figures once and compared them with a
read six seconds later. The dashboard publishes on a five-second timer whose first fire is
five seconds after it starts, so on a fast runner the first read landed before anything had
been published: it carried no publish time, both numbers came back `-1`, and the step failed
a build whose second read was perfectly healthy. The probe now waits for the record to
appear and prints how long it waited, and the app publishes once before its timer starts so
the rectangle has figures from the first frame. A check whose result depends on how quickly
the runner got there is measuring the runner.
**A frame check names the process and the source file that draws what it captures.**
`rectangle-window.bmp` was described for weeks as "the card", and four commits were
made against `app/lib/widget_view.dart` on the strength of it. The window in that frame
is drawn by `app/windows/runner/native_card.cpp`, a native window in the dashboard's
process; `widget_view.dart` was a `--widget` path nothing launched, and it has since been
deleted along with the flag. The frames were
therefore pictures of a surface none of those commits touched, and they could not have
shown otherwise - a picture says what was drawn and never by which code.

So a check that photographs a window states in its output which process and which
source file draw it, and the window itself carries a trace the step reads back: the
strip writes what it read and what it drew to `%TEMP%\gexonet-widget.log`, the step
prints those lines beside each photograph, and the step FAILS when the file is missing.
A missing trace is the strongest signal in the set - it is what said the Dart card was
not running at all - so it is a failure, never a warning. A picture with no line behind
it is how a set of goldens came to describe a card nobody sees.

**A photograph is read from the screen, and only from the screen once the window is proved
to be at those pixels.** Asking a window to paint itself - `PrintWindow` - does not copy
pixels: it sends `WM_PRINTCLIENT` to the target, so the target's paint handler runs in the
*caller's* process and thread. The card's paint path is the app's own code, built for the
app's process, drawing with a DirectWrite factory, fonts and brushes that live there; run
inside the probe it is drawing with another process's state. On 16 December 2026 that took
the probe down with an access violation (`0xC0000005`) while photographing the banner, with
the app still alive a second earlier. The fault was in the probe, not the card - and it was
a warning, because any screenshot, thumbnail or preview feature added later would make the
same call on a user's machine and fail the same way.

So the probe captures from the screen first, and `PrintWindow` survives only as a last
resort for a window a screen capture cannot trust. When it runs it prints that it is running
the app's paint code in this process.

A screen capture reads pixels, so the picture is worth nothing unless the window is what is
at those pixels. Before it trusts a frame the probe proves the window is visible, topmost,
the size the card is meant to be (320x190), wholly on the desktop, and that the window owning
each of five points inside the rectangle is the card and not something drawn in front of it.
If that proof fails the probe refuses the screen route; if neither route then produces a
picture, the frame FAILS rather than saving a picture of the desktop. `unobscured` in the
probe's JSON says which of the two it was.

**A fallback has to be distinguishable from an answer.** The card reads the monthly limit
from `limits.list` and keeps the copy in the dashboard's published record as a fallback.
That fallback was applied whenever the table had no row - which is also what a cleared row
looks like - so deleting the limit could not produce a limit-free card: the no-limit frames
still drew "120 GB Left" two seconds after the row was gone, and only the "Today" figure
moved. A query that succeeds and returns no rows is an ANSWER: there is no limit, and the
copy must be ignored. The copy is a fallback only when the query itself fails. The same
shape decides the mode read and the package read: a stale value outlives the row that
justified it unless "nothing there" and "could not ask" are told apart.

**Assert what the drawing process says it drew, not only that pixels differ.** Two frames
that both drew the same limit differed by 1477 pixels, because the "Today" line changes
every second; a whole-picture comparison passed while the no-limit face had never been
photographed. A frame check asserts the card's own trace (`remaining=` above zero for a
limit, none for no limit) and compares the figure band, rows 18-50, with
`tools/check_figure_band.py`.
