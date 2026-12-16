# GexoNet 0.1.2

Draft, written from the diff between v0.1.1 and the current main. Not published:
a release needs his word.

## عربي

**المستطيل صار لك أنت تحدّده.** في شاشة "المستطيل" أربعة مفاتيح: أن يبقى فوق النوافذ، أو أن يجلس على سطح المكتب خلف نوافذك، وأن يتجاهل الفأرة، وأن يختفي في وضع ملء الشاشة. الاختيار بين "فوق النوافذ" و"على سطح المكتب" اختيار واحد، لأن النافذة لا تكون أمام كل شيء وخلف كل شيء في الوقت نفسه. وتُطبَّق فورًا، دون إعادة تشغيل.

**مفتاحان يعيدانك إن أغلقت على نفسك.** لو فعّلت "تجاهل الفأرة" فلا شيء في المستطيل يقبل النقر. اضغط **Ctrl+Alt+L** فتعود الفأرة إلى المستطيل ويأتي إلى المقدمة. وإن أغلقت النافذة الكبيرة، **Ctrl+Alt+G** يعيدها. وإن كان المفتاح محجوزًا لبرنامج آخر، تقول الشاشة ذلك بدلًا من أن تتركك تبحث عن مفتاح لا يعمل.

**سجل تقرأه.** أمس بتاريخه، وآخر 24 ساعة، وآخر 7 أيام، ثم كل برنامج ساعة بساعة على مقياس واحد: العمود يعني القدر نفسه من البيانات في كل صف، والفراغ أعلاه هو ما لا يظهر من البرامج. الأرقام على الشاشة الواحدة تُقارَن ببعضها في اختبار، فلا يمكن أن يقول السجل رقمًا وينقضه رسم تحته.

**التنبيه يصل إليك خارج النافذة.** عندما يقترب حدّ تحدّده أو يبلغه، يظهر على المستطيل نفسه، ويصل إشعار من Windows، وتقول النافذة الكبيرة متى حدث ذلك ("قبل 3 ساعات") لا أنه حدث فقط.

**الحجب لا يدّعي ما لم يقبله Windows.** إذا رفض Windows القاعدة — وهذا يحدث كثيرًا على الأجهزة التي تديرها جهة عمل — لا يُسجَّل شيء، ويبقى المفتاح مطفأً، وتقرأ سببًا واضحًا. الحجب الذي يظهر مفعّلًا وهو لا يحجب أسوأ من عدم الحجب.

**والأرقام تقول عن نفسها.** إذا توقّف القياس لأن Windows أغلق الجلسة، أو تأخّر تحديث السرعة، أو فقد القياس أحداثًا، أو تعذّرت قراءة السجل، تقول الشاشة ذلك بدلًا من أن تعرض صفرًا أو رقمًا قديمًا كأنه الحاضر.

## English

**The rectangle is yours to shape.** A Rectangle screen with four switches: stay above other windows, sit on the desktop behind them, ignore the mouse, hide in fullscreen. Above and on the desktop are exclusive, because a window cannot be in front of everything and behind everything at once. They apply immediately, without a restart.

**Two keys for the two ways to strand yourself.** With "ignore the mouse" on, nothing on the rectangle takes a click. **Ctrl+Alt+L** gives it its mouse back and brings it forward; **Ctrl+Alt+G** brings the dashboard back after you close it. If another program already owns a key, the screen says so instead of leaving you pressing a key that does nothing.

**A history you can read.** Yesterday with its date, the last 24 hours, the last 7 days, then every program hour by hour on one shared scale: a column means the same number of bytes in every row, and the space above it is the traffic the programs shown do not account for. Two charts on one screen are compared against each other by a test, so the screen cannot state a figure that its own chart contradicts.

**Alerts reach you outside the window.** When a budget you set is close or reached, the rectangle says so, Windows shows a notification, and the dashboard says when it happened ("3 h ago") rather than only that it did.

**A block claims only what Windows accepted.** If Windows refuses the rule - common on a machine managed by an employer - nothing is recorded, the switch stays off, and you read why. A switch that says blocked while the program keeps talking is worse than no block.

**And the numbers say what they are.** If measurement stopped because Windows closed the session, if the live figure stopped updating, if events were lost, or if the history could not be read, the window says so instead of showing a zero or an old figure as if it were now.

## Upgrade

**A stored `strip_view` is ignored, and the chart appears exactly when the mode allows one.** The strip's look is decided by «الوضع» where it is drawn; the old copy of that answer is no longer read, so an existing database's `strip_view` value has no effect.

## Install

Download `gexonet-setup-0.1.2.exe` and run it. Windows asks for administrator rights once, during the install; the app does not ask again. Installs to `C:\Program Files\GexoNet`, adds a Start Menu entry, and creates one scheduled task named **GexoNet measurement service** that starts the meter at login.

History lives in `%LOCALAPPDATA%\GexoNet\`; the rectangle's geometry and its four switches in `HKCU\Software\GexoNet`.

## Remove

Settings > Apps > GexoNet > Uninstall. It deletes the scheduled task, removes every firewall rule the app wrote, and deletes the program files. Your history stays on purpose.

## What is measured, and what is not

Measured on the build machine, per commit, by the gates: the rectangle window exists in the Release build the installer ships (and the check fails when the launch is switched off); the logon task is created, found, run, comes up elevated, deleted, gone; per-process bytes against the adapter's own counter (0.15% apart at 50 MB); a firewall rule written, listed, removed, listed again empty; 63 app tests including goldens in both languages, 69 core cases.

Not measured, and it will stay that way until his machine sees it:

- **The Windows notification from the rectangle.** A build machine has no interactive desktop session, so the balloon cannot be observed there. The code path runs and the call returns success; whether the balloon appears is unproven.
- The four rectangle switches doing what they say on a real desktop: what is proven is that the value is saved, read back and handed to the window.
- The two keys arriving: a build machine has no keyboard to send a global hotkey.
- Windows 10, multi-monitor, display scaling other than 100%, VPN adapters, games with anti-cheat.

## Checksum

Added when the build is cut, from the artifact the gates produced.
