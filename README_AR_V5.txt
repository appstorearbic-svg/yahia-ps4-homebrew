تحديث GTXMOD V5 - تصميم واجهة المنشورات والتفاصيل

التعديلات:
- إطار أحمر كامل ومضيء حول التصنيف المحدد عند التركيز على التصنيفات.
- إطار أحمر كامل ومضيء حول المنشور المحدد عند التركيز على المنشورات.
- بطاقة المنشور أصبحت تحتوي فقط على:
  1. صورة المنشور.
  2. #التصنيف.
  3. اسم المنشور.
  4. اضغط X لعرض معلومات.
- عند الضغط X تظهر شاشة تفاصيل مرتبة:
  - صورة المنشور في الجهة اليسرى.
  - الاسم والتصنيف والسيرة الذاتية والحجم في الجهة اليمنى.
  - زر واضح في الأسفل: اضغط X للتثبيت.
  - O يرجع إلى القائمة.
- الضغط X مرة ثانية داخل شاشة التفاصيل يبدأ التثبيت.
- تم الحفاظ على cache الصور ودعم GIF المتحرك من تحديث V4.

استبدل الملفات التالية داخل مشروع ~/yahia-cloud-build:

src/gtxmod-mod-installer/installer/main.cpp
src/gtxmod-mod-installer/installer/mod_catalog.cpp
src/gtxmod-mod-installer/installer/mod_catalog.hpp
src/gtxmod-mod-installer/installer/preview.cpp
src/gtxmod-mod-installer/installer/preview.hpp

أوامر Termux:

cd ~/yahia-cloud-build
curl -L --fail --retry 3 "رابط-حزمة-V5" -o "$HOME/GTXMOD-V5-UI.zip"
unzip -o "$HOME/GTXMOD-V5-UI.zip" -d .

git diff --check
git status --short

git add \
  src/gtxmod-mod-installer/installer/main.cpp \
  src/gtxmod-mod-installer/installer/mod_catalog.cpp \
  src/gtxmod-mod-installer/installer/mod_catalog.hpp \
  src/gtxmod-mod-installer/installer/preview.cpp \
  src/gtxmod-mod-installer/installer/preview.hpp

git commit -m "redesign post cards and details screen"
git push origin master

ابنِ الحزمة:

RUN_ID=$(gh run list --repo appstorearbic-svg/yahia-ps4-homebrew --workflow build-mod-installer.yml --limit 1 --json databaseId --jq '.[0].databaseId')
echo "RUN_ID=$RUN_ID"
gh run watch "$RUN_ID" --repo appstorearbic-svg/yahia-ps4-homebrew --exit-status

بعد نجاح البناء:

rm -rf "$HOME/GTXMOD-V5-download"
mkdir -p "$HOME/GTXMOD-V5-download"
gh run download "$RUN_ID" --repo appstorearbic-svg/yahia-ps4-homebrew --name GTXMOD-Mod-Installer-PS4 --dir "$HOME/GTXMOD-V5-download"
mkdir -p /sdcard/Download/pkg/finish
find "$HOME/GTXMOD-V5-download" -type f -name 'GTXMOD-Mod-Installer.pkg' -exec cp -f {} /sdcard/Download/pkg/finish/ \;
ls -lh /sdcard/Download/pkg/finish/GTXMOD-Mod-Installer.pkg

اختبار PS4:
- السهم للأعلى: التركيز على التصنيفات، ويظهر إطار أحمر حول التصنيف المحدد.
- السهم للأسفل: التركيز على المنشورات، ويظهر إطار أحمر حول المنشور المحدد.
- يمين/يسار: تغيير المنشور بسرعة.
- X: فتح شاشة التفاصيل.
- X مرة ثانية: بدء التثبيت.
- O: رجوع.
