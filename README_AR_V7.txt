تحديث GTXMOD V7

التعديلات:

- التحديد الأحمر واحد فقط وينتقل بين التصنيف والمنشورات حسب التركيز.
- عند فقدان الإنترنت تظهر شاشة سوداء:
  «يجب عليك الاتصال بالإنترنت» باللون الأحمر.
  «اضغط مثلث لإعادة التحميل» باللون الأخضر.
- زر الدائرة من الصفحة الرئيسية يخرج من التطبيق طبيعيًا، ولا يستدعي shutdown للشبكة إذا لم تتم تهيئتها.
- أضيفت صورة GTXMOD المرفقة في assets/images/GTXMOD-header.png داخل الهيرو.
- النص في الهيرو أصبح يسار الصورة:
  طوّر تجربتك في
  GTA V
  مودات مختارة لجهاز PS4 المعدّل.
- أضيف تصنيف «أحدث المنشورات» بعد «الكل» وقبل «سيارات».
- ترتيب الأحدث يعتمد على createdAt أو publishedAt أو date إن كانت موجودة، وإلا يحافظ على ترتيب mods.json.
- أضيف شريط «اضغط مربع للبحث».
- البحث تقريبي: يطابق جزء الكلمة أو بداية الكلمة أو فرقًا بسيطًا في الكتابة.
- iraq و iraqi يطابقان العراق/العراقية عند وجودها في بيانات عربية.
- لوحة البحث تدعم الإنجليزية والأرقام.
- زر R2 يبدّل إلى لوحة عربية.
- زر L2 يضيف مسافة للبحث المركب مثل «طيارة ورقية».
- زر X يضيف حرفًا.
- زر مثلث يحذف آخر حرف.
- زر مربع ينفذ البحث.
- زر O يلغي البحث.

الملفات:
- src/gtxmod-mod-installer/installer/main.cpp
- src/gtxmod-mod-installer/installer/mod_catalog.cpp
- src/gtxmod-mod-installer/installer/mod_catalog.hpp
- src/gtxmod-mod-installer/assets/images/GTXMOD-header.png

الأوامر:

cd ~/yahia-cloud-build
curl -L --fail --retry 3 "رابط حزمة V7" -o "$HOME/GTXMOD-V7-update.zip"
unzip -o "$HOME/GTXMOD-V7-update.zip" -d .
git diff --check
git status --short

git add \
  src/gtxmod-mod-installer/installer/main.cpp \
  src/gtxmod-mod-installer/installer/mod_catalog.cpp \
  src/gtxmod-mod-installer/installer/mod_catalog.hpp \
  src/gtxmod-mod-installer/assets/images/GTXMOD-header.png

git commit -m "add offline screen latest category search and header image"
git push origin master

RUN_ID=$(gh run list --repo appstorearbic-svg/yahia-ps4-homebrew --workflow build-mod-installer.yml --limit 1 --json databaseId --jq '.[0].databaseId')
echo "RUN_ID=$RUN_ID"
gh run watch "$RUN_ID" --repo appstorearbic-svg/yahia-ps4-homebrew --exit-status

rm -rf "$HOME/GTXMOD-V7-download"
mkdir -p "$HOME/GTXMOD-V7-download"
gh run download "$RUN_ID" --repo appstorearbic-svg/yahia-ps4-homebrew --name GTXMOD-Mod-Installer-PS4 --dir "$HOME/GTXMOD-V7-download"
mkdir -p /sdcard/Download/pkg/finish
find "$HOME/GTXMOD-V7-download" -type f -name 'GTXMOD-Mod-Installer.pkg' -exec cp -f {} /sdcard/Download/pkg/finish/ \;
ls -lh /sdcard/Download/pkg/finish/GTXMOD-Mod-Installer.pkg
