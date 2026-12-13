# GexoNet plan pages: relay note

Written 13 Dec 2026, 21:52 EET, by the task that expires 22:51 tonight. Purpose: let a fresh agent add the service-traffic limitation to the engineering and interface pages without this one.

## 1. Where the sources live

Page sources are React projects in the agent workspace, one directory per page:

- Engineering page: /downloads/gx-eng (entry src/App.tsx, ~9 KB, imports from @instinct/files)
- Interface page: /downloads/gx-ux (entry src/App.tsx, ~5.7 KB, same imports)

There is no build config, no package.json and no repo: the platform renderer supplies the components. The product code (the app itself) is in the repo abodo-git/GexoNet and is not needed to edit a page.

The workspace is private to one agent and does not transfer, so both project trees are attached to this note as gexonet-pages-src.tar.gz (60 KB, gx-eng/ and gx-ux/ under src/). If /downloads/gx-eng or /downloads/gx-ux is missing in the new workspace, unpack the tarball there before editing.

## 2. Source to published URL

Both pages are PRIVATE hosted Files republished in place; the link never changes.

File IDs (stable):
- Engineering: file-01M9P0GHENNE6APTREDRJA4YVA
- Interface: file-01M9P0GHKWSAN85M0PA8VZ81PX

Steps, per page:

1. Edit src/App.tsx in the project directory.
2. Optional but expected here: render at phone width and look at it, because the pages are Arabic RTL and bidi can reorder numbers.
   workspace box: node /skills/platform/files/render/render.mjs --project /downloads/gx-eng --width 390 --out /tmp/r.png
   (output is 2x; crop with PIL before viewing)
3. Build:
   tools file build --file-id <ID> --operation-id gx-eng-build-NN --path /downloads/gx-eng --json
   take .revisionId from the result. Use a new NN each time; reuse an operation ID only to retry the identical request.
4. Read the current generation, then publish:
   tools file read --file-id <ID> --json          (take .generation)
   tools file publish --file-id <ID> --generation <gen> --operation-id gx-eng-pub-NN --revision-id <revisionId> --preview-images '[]' --preview-description '<Arabic first sentence>' --json
   --preview-images '[]' keeps the link card text-only, which is deliberate for these pages.
5. Check .failure is null and .url is the URL in section 3.

Credential: none is printed anywhere and none is needed by hand. The tools CLI runs with the user's own authority on this account; there is no token, key or password to look up or paste. The only identifiers a successor needs are the file IDs above, which are also recorded in /tmp/gexonet-files.env in this agent's tools box (that file does not transfer; the IDs are written out here instead).

Operation IDs used so far on these two pages: engineering through gx-eng-build-21 / gx-eng-pub-21, interface through gx-ux-build-7 / gx-ux-pub-7. Continue the numbering.

## 3. The pages as they stand now

- Engineering: https://files.instinct.com/599mrtibox00
  file-01M9P0GHENNE6APTREDRJA4YVA, generation 19, published revision filerevision-01M9RBM9KQP57P1PR93SKBA5X0
- Interface: https://files.instinct.com/jsf7lcj5cjto
  file-01M9P0GHKWSAN85M0PA8VZ81PX, generation 6, published revision filerevision-01M9RBN4EBJ1WXWQ3980ZN47Y7

If a successor sees a different published revision, someone else has published since; read the current source before editing rather than assuming these files are current.

## 4. The one line already on the interface page (do not duplicate or contradict)

It is a note under the acceptance gate, headed "الحد اللي البرنامج ما يقدرش ينفذه":

"لو حطيت حد البرنامج ما يقدرش ينفذه، بيترفض والسبب بيتقال بالاسم زي ما هو، واللي كتبته بيفضل في الخانات، فمش بتبدأ من الأول."

The service-traffic limitation is a different fact (what the meter can see, not what the app accepts), so it needs its own note and must not be folded into that sentence.

## 5. Where the limitation slots in

Engineering page: inside the existing item "دقة القياس والمنسوبية" (measurement accuracy and attribution), which already ends with a "اللي لسه:" list of what is not yet proven (local-interface traffic against the Windows usage screen, process-ID reuse, and a second copy of a transfer with no program attached). The service-traffic finding belongs as a clause in that same open list, naming the case a person is most surprised by (Windows Update). No new sibling entry: that item is already the accuracy/attribution item, and a separate one would read as a second topic.

Also on that page, the note "الرفض سلوك واحد، مش تلات إصلاحات" already ends by saying the refusals are protection against wrong input, not evidence that the numbers a limit is measured against are right, and that the accuracy item is still open. If the limitation lands, that sentence stays true and needs no change.

Interface page: there is no accuracy section and the fact rows are one-line values, so do not add a fact row. Put the limitation in a note next to the existing "الحد اللي البرنامج ما يقدرش ينفذه" note, in the same reader's terms: what the number on the card does not include, and what a person should therefore not conclude from it. The page's "الصدق" fact row (zero has a written reason, an old reading shows a dash) is about honesty of the display, not coverage, so it is the wrong place.

## 6. What I do not know

Whether the answer is "service traffic is attributed to no program's row" or something narrower. That is the build task's open question; this note does not guess it, and the pages must not state it until it is answered. Nothing about service traffic is on either page now, so nothing there can be read as closing it.
