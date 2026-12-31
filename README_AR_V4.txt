تحديث GTXMOD V4 - إصلاح بطء الانتقال والصور وGIF

التغييرات:
1. لم يعد البرنامج ينزّل صورة جديدة أثناء ضغط يمين/يسار.
2. تمت إضافة cache للصور داخل:
   /data/GTXMOD/previews/
3. صور أول 12 منشورًا تُحمّل مسبقًا بعد تحديث القائمة.
4. جميع بطاقات المنشورات تعرض الصورة المخزنة، وليس المنشور المحدد فقط.
5. تم الحفاظ على نسبة أبعاد الصور باستخدام drawFit.
6. تمت إضافة قراءة GIF متعددة الإطارات عبر:
   stbi_load_gif_from_memory
7. يتم احترام مدة كل إطار GIF، وتتم إعادة رسم الواجهة تلقائيًا أثناء الحركة.
8. تمت إضافة حقل video إلى بيانات المنشور حتى يطابق كود V3 بنية mods.json.

الملفات الموجودة في هذه الحزمة تستبدل الملفات التي تحمل نفس المسارات داخل مشروع:
~/yahia-cloud-build

قبل الاستبدال احتفظ بنسخة احتياطية من المشروع.

بعد فك الحزمة:

cd ~/yahia-cloud-build
python3 - <<'PY'
from pathlib import Path
p=Path('src/gtxmod-mod-installer/installer/preview.cpp')
p.write_text(p.read_text().rstrip()+'\n')
PY

git diff --check
git status --short

git add \
  src/gtxmod-mod-installer/installer/main.cpp \
  src/gtxmod-mod-installer/installer/mod_catalog.cpp \
  src/gtxmod-mod-installer/installer/mod_catalog.hpp \
  src/gtxmod-mod-installer/installer/preview.cpp \
  src/gtxmod-mod-installer/installer/preview.hpp

git commit -m "fix preview cache navigation and animated gif"
git push origin master

ثم راقب البناء:

RUN_ID=$(gh run list --repo appstorearbic-svg/yahia-ps4-homebrew --workflow build-mod-installer.yml --limit 1 --json databaseId --jq '.[0].databaseId')
echo "RUN_ID=$RUN_ID"
gh run watch "$RUN_ID" --repo appstorearbic-svg/yahia-ps4-homebrew --exit-status

بعد النجاح:

rm -rf "$HOME/GTXMOD-Mod-Installer-download"
mkdir -p "$HOME/GTXMOD-Mod-Installer-download"
gh run download "$RUN_ID" --repo appstorearbic-svg/yahia-ps4-homebrew --name GTXMOD-Mod-Installer-PS4 --dir "$HOME/GTXMOD-Mod-Installer-download"
mkdir -p /sdcard/Download/pkg/finish
find "$HOME/GTXMOD-Mod-Installer-download" -type f -name '*.pkg' -exec cp -f {} /sdcard/Download/pkg/finish/ \;
ls -lh /sdcard/Download/pkg/finish/GTXMOD-Mod-Installer.pkg

اختبار PS4:
- احذف نسخة GTXMOD القديمة.
- ثبّت PKG الجديد.
- افتح التطبيق بعد تفعيل HEN.
- ادخل إلى المنشورات.
- جرّب يمين/يسار عدة مرات.
- تأكد أن صور البطاقات السابقة لا تختفي.
- جرّب منشورًا بصيغة GIF وتأكد من حركته.

ملاحظة: يتم تحميل أول 12 منشورًا مسبقًا. إذا كان الموقع يحتوي عددًا كبيرًا من الصور، قد يستغرق تحديث القائمة وقتًا أطول مرة واحدة، لكن الانتقال بين المنشورات بعد ذلك لا ينتظر تنزيلًا جديدًا.
