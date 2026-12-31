تحديث GTXMOD V6 - إصلاح لون التحديد واتجاه الحروف الإنجليزية

تم إصلاح مشكلتين:

1. لون التحديد:
   كان الثابت RED معرفًا بقيم RGB زرقاء، لذلك كان الإطار المطلوب أحمر يظهر أزرق.
   أصبح الآن أحمر فعليًا RGB = 255,55,65.

   النتيجة:
   - التصنيف المحدد يظهر بإطار أحمر.
   - المنشور المحدد يظهر بإطار أحمر.
   - عند الانتقال بين الخيارات ينتقل الإطار الأحمر مع الخيار الجديد.

2. اتجاه الإنجليزية داخل النص العربي:
   تم تعديل دالة رسم النص حتى تعكس مقاطع ASCII فقط قبل رسمها داخل المسار العربي.
   لذلك تظهر الآن:
   BYD وليس DYB
   PS4 وليس 4SP

الملف المعدل في هذه الحزمة:

src/gtxmod-mod-installer/installer/main.cpp

الأوامر:

cd ~/yahia-cloud-build
curl -L --fail --retry 3 "رابط-حزمة-V6" -o "$HOME/GTXMOD-V6-fixes.zip"
unzip -o "$HOME/GTXMOD-V6-fixes.zip" -d .
git diff --check
git status --short

git add src/gtxmod-mod-installer/installer/main.cpp
git commit -m "fix red selection and english text direction"
git push origin master

RUN_ID=$(gh run list --repo appstorearbic-svg/yahia-ps4-homebrew --workflow build-mod-installer.yml --limit 1 --json databaseId --jq '.[0].databaseId')
echo "RUN_ID=$RUN_ID"
gh run watch "$RUN_ID" --repo appstorearbic-svg/yahia-ps4-homebrew --exit-status

بعد النجاح نزّل artifact GTXMOD-Mod-Installer-PS4 وثبّت GTXMOD-Mod-Installer.pkg الجديد.
