# GexoNet 0.1.3

## عربي

**المستطيل هو البرنامج، وقد صار يُرسم داخل البرنامج نفسه.** في الإصدارات السابقة كان هناك مستطيلان: واحد تراه، وآخر مكتوب بلغة أخرى لا يفتحه شيء. هذا الإصدار يحذف الثاني، ويُرسم المستطيل الأول في نافذته الخاصة داخل البرنامج، فلا يمكن أن يختلف الاثنان ولا أن يعرض أحدهما رقمًا لا يعرفه الآخر.

**ثلاثة أوجه، تختار بينها من شاشة «المستطيل».** وجه السرعة كما كان: التنزيل والرفع واليوم وأسرع برنامج. ووجه **«الباقي»**: أكبر رقم في البطاقة هو ما بقي لك من حدّك الشهري، وتحته الباقة وما استهلكته اليوم وتاريخ التجديد. ووجه **«حساب الشهر»**: ما بلغه الشهر وأكثر برنامج استهلك منه. والاختيار يُحفظ ويُقرأ من الإعداد نفسه، فلا يعود المستطيل إلى وجه لم تختره بعد إعادة التشغيل.

**«الباقي» يقرأ حدّك من قاعدة البيانات، لا من نافذة أخرى.** الحدّ الشهري وباقة التجديد صفوف في قاعدة البيانات، فصار المستطيل يقرأها بنفسه. معنى ذلك أن إغلاق النافذة الكبيرة لا يمحو حدّك من البطاقة: يبقى الرقم كما هو، ويبقى تاريخ التجديد، ولا يشيخ إلا الرقم الذي لا يعرفه إلا القياس نفسه — فيظهر باهتًا وبجانبه عمره بالثواني والدقائق.

**وإن لم تكن وضعت حدًّا بعد، تقول البطاقة ذلك.** «لا حدّ شهري بعد» بدلًا من شرطة فارغة تبدو كعطل.

**أول نصف ساعة تقول «ما زال يجمع».** في أول تشغيل يكون نصف الساعة عمودين في طرف صندوق فارغ، وهو ما يُقرأ كرسم معطوب لا كرسم صغير. فتقول البطاقة «ما زال يجمع» حتى يمرّ نصف ساعة كامل على بدء القياس، ثم ترسم الأعمدة. والقاعدة بالساعة لا بعدد الأعمدة: نصف ساعة هادئ نافذة كاملة، ويُرسم.

**تاريخ التجديد كاملًا.** «يتجدد في 3 يناير» بدلًا من «يتجدد في 3»: البطاقة تحسب التاريخ القادم من يوم التجديد المحفوظ وتعرضه بالشهر، في اللغتين.

**والكتلة في وسط البطاقة.** الرقم والحقائق تحته صاروا كتلة واحدة في وسط المستطيل، والنص محاذًى إلى جهة القراءة داخلها، في الوجهين، بالعربية والإنجليزية.

**التنبيه يظهر على المستطيل نفسه.** عند الاقتراب من الحدّ أو بلوغه يظهر شريط على البطاقة نفسها، بالعربية إن كانت البطاقة عربية.

## English

**The rectangle is the program, and the program now draws it.** Earlier versions had two rectangles: one you could see, and a second one written in another language that nothing opened. This release deletes the second and draws the first in its own window inside the program, so the two can no longer disagree and one cannot show a figure the other does not know.

**Three faces, chosen on the Rectangle screen.** The speed face as before: down, up, today and the fastest program. The **Left** face: the biggest number on the card is what remains of your monthly limit, with the package, today's use and the renewal date under it. And the **This month** face: what the month has come to and the program that used most of it. The choice is saved and read from the setting itself, so the rectangle does not come back on a face you did not choose after a restart.

**Left reads your limit from the database, not from another window.** The monthly limit and the package renewal are rows in the database, and the rectangle now reads them itself. So closing the dashboard no longer erases your limit from the card: the figure stays, the renewal date stays, and only the number that only the meter can know goes old - dimmed, with its age beside it.

**And when you have not set a limit, the card says so.** "No monthly limit yet" instead of a bare dash that reads as a fault.

**The first half hour says "Still collecting".** On a new install, half an hour of chart is two bars at the edge of an empty box, which reads as a broken chart rather than a young one. The card says "Still collecting" until a full half hour has passed since counting began, then draws the columns. The rule is the clock and not the number of bars: a quiet half hour is a full window, and it draws.

**The renewal date, complete.** "Renews on 3 Jan" instead of "Renews on 3": the card works out the next date from the stored renewal day and shows it with its month, in both languages.

**And the block sits in the middle of the card.** The figure and the facts under it are one block in the centre of the rectangle, with the text aligned to the reading edge inside it, in both faces and both languages.

**The alert appears on the rectangle itself.** As a limit approaches or is reached, a band appears on the card, in the language the card is read in.

## Install

Download `gexonet-setup-0.1.3.exe` and run it. Windows asks for administrator rights once, during the install; the app does not ask again. Installs to `C:\Program Files\GexoNet`, adds a Start Menu entry, and creates one scheduled task named **GexoNet measurement service** that starts the meter at login.

**This build is not code-signed, so Windows will warn you.** You will see **"Windows protected your PC"** with the publisher shown as unknown. That is expected for this build: it means no code-signing certificate was bought for it, not that anything is wrong with the file. Click **More info**, then **Run anyway**, and the install proceeds normally. If you would rather not, do not run it.

History lives in `%LOCALAPPDATA%\GexoNet\`; the rectangle's geometry and its switches in `HKCU\Software\GexoNet`.

## Upgrade

0.1.3 installs **over** 0.1.2 in place: the installer carries the same product identity as 0.1.2, so it replaces that install rather than sitting beside it, and your history and settings are kept. Nothing needs uninstalling first.

## Remove

Settings > Apps > GexoNet > Uninstall. It deletes the scheduled task, removes every firewall rule the app wrote, and deletes the program files. Your history stays on purpose.

## What is measured, and what is not

Measured on the build machine, per commit, by the gates: the rectangle window exists in the Release build the installer ships; every face of the card is photographed and the photograph is tied to a line the card itself writes, so a frame cannot pass as a face it never drew; the no-limit face and the still-collecting face each fail the run if they are missing or identical to another face; the logon task is created, found, run, comes up elevated, deleted, gone; per-process bytes against the adapter's own counter; a firewall rule written, listed, removed, listed again empty; the installer builds from the same commit the tag points at.

Not measured, and it will stay that way until a real machine sees it:

- **Installing over 0.1.2.** The installer carries the same product identity as 0.1.2 and removes the scheduled task on uninstall, and that is checked in the script; the upgrade itself has not been performed on a machine that already had 0.1.2.
- **The Windows notification.** A build machine has no interactive desktop session, so the balloon cannot be observed there.
- The rectangle's switches on a real desktop, the two global hotkeys arriving, Windows 10, multi-monitor, display scaling other than 100%, VPN adapters, games with anti-cheat.

## Checksum

The installer attached to this release is the one the gates built from the commit the tag points at. Its size and sha256 are on the release page beside the download, and comparing them after downloading is how you know you have that file and not another.

They are not written into this document on purpose: an installer is built after the document is committed, so a hash typed in here would either be a guess or would force the tag to move after the fact. The release page is the only place the number can be true.
