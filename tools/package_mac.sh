set -euo pipefail

archive=$1
built="$archive/Mac/Combate-Mac-Shipping.app"
version=$(plutil -extract CFBundleShortVersionString raw "$built/Contents/Info.plist")
arch=$(lipo -archs "$built/Contents/MacOS/Combate-Mac-Shipping")
folder="Combate-$version-Mac-${arch// /-}"
preview="$archive/$folder"
app="$preview/Combate.app"

test ! -e "$preview.zip"
mkdir "$preview"
cp -R "$built" "$app"
mv "$app/Contents/MacOS/Combate-Mac-Shipping" "$app/Contents/MacOS/Combate"
xcrun strip -S -x "$app/Contents/MacOS/Combate"
for key in CFBundleExecutable CFBundleName CFBundleDisplayName; do
    plutil -replace "$key" -string Combate "$app/Contents/Info.plist"
done
codesign --force --sign - --timestamp=none --entitlements unreal/Build/Mac/Resources/Sandbox.NoNet.entitlements "$app"
codesign --verify --deep --strict "$app"

cp PREVIEW-TERMS.txt unreal/PLAY.txt assets/{CREDITS,MHR-LICENSE,OFL}.txt "$preview"
cd "$archive"
ditto -c -k --keepParent --norsrc --noextattr --noqtn "$folder" "$folder.zip"
shasum -a 256 "$folder.zip" | tee "$folder.zip.sha256"
