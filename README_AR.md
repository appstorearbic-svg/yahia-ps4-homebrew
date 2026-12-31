# حل رفض GitHub لحجم orbx.zip — Termux

GitHub رفض `orbx.zip` لأنه أكبر من 100 MB. ما تحتاج تعيد تنزيل الأرشيف الكبير: الملف موجود أصلًا في نسخة مشروعك بعد تطبيق التحديث. هذي الحزمة الصغيرة تضيف workflow يعيد تكوين الأرشيف على GitHub Actions، وقاعدة gitignore للنسخة المجمّعة.

## تحويل الـcommit المحلي المرفوض إلى قطع أصغر

نفّذ من جذر المشروع `~/yahia-cloud-build`. الأوامر تقسم الأرشيف الموجود إلى ثلاث قطع 90 MiB، تزيل الملف الكبير من الـindex وسجل الـcommit المحلي الذي فشل دفعه، ثم تعدّل نفس الـcommit بدل إضافة commit جديد فوقه.

```sh
set -e
cd ~/yahia-cloud-build
unzip -o /sdcard/Download/GTXMOD-v1.05-GitHub-LimitFix-Termux.zip -d .
mkdir -p orbx-parts
rm -f orbx-parts/orbx-v1.5.part*
split -b 90M -d -a 2 \
  src/gtxmod-mod-installer/assets/orbx/orbx.zip \
  orbx-parts/orbx-v1.5.part
ls -lh orbx-parts/orbx-v1.5.part*
cat orbx-parts/orbx-v1.5.part00 \
    orbx-parts/orbx-v1.5.part01 \
    orbx-parts/orbx-v1.5.part02 > "$HOME/orbx-v1.5-check.zip"
cmp "$HOME/orbx-v1.5-check.zip" \
  src/gtxmod-mod-installer/assets/orbx/orbx.zip
rm -f "$HOME/orbx-v1.5-check.zip"
git rm --cached src/gtxmod-mod-installer/assets/orbx/orbx.zip
rm -f src/gtxmod-mod-installer/assets/orbx/orbx.zip
git add .gitignore .github/workflows/build-mod-installer.yml \
  orbx-parts/orbx-v1.5.part00 \
  orbx-parts/orbx-v1.5.part01 \
  orbx-parts/orbx-v1.5.part02
git diff --cached --check
git status --short
git commit --amend --no-edit
git push
```

إذا نجح `git push`، تابع البناء والتنزيل من GitHub Actions (لا تشغّل `make` محليًا):

```sh
RUN_ID=$(gh run list --repo appstorearbic-svg/yahia-ps4-homebrew \
  --workflow build-mod-installer.yml --limit 1 \
  --json databaseId --jq '.[0].databaseId')
echo "RUN_ID=$RUN_ID"
gh run watch "$RUN_ID" --repo appstorearbic-svg/yahia-ps4-homebrew --exit-status
rm -rf "$HOME/GTXMOD-v1.05-download"
mkdir -p "$HOME/GTXMOD-v1.05-download"
gh run download "$RUN_ID" --repo appstorearbic-svg/yahia-ps4-homebrew \
  --name GTXMOD-Mod-Installer-PS4 --dir "$HOME/GTXMOD-v1.05-download"
find "$HOME/GTXMOD-v1.05-download" -type f \
  -name 'GTXMOD-Mod-Installer.pkg' \
  -exec cp -f {} /sdcard/Download/GTXMOD-v1.05.pkg \\;
ls -lh /sdcard/Download/GTXMOD-v1.05.pkg
```

GitHub Actions يعيد جمع القطع إلى `assets/orbx/orbx.zip` ويفحص CRC قبل بناء PKG. لم يتم push أو build من هذه الجلسة.
