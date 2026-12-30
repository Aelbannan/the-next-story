# The Next Story for Android

An app around the native game: `TheNextStoryActivity` extends SDL3's `SDLActivity`, asks for a disc image,
and runs `libmain.so`.

**Device:** 64-bit ARM (`arm64-v8a`), Android 9 (API 28) or later, Vulkan 1.1 or later. Devices with
16 KB memory pages are supported.

## 1. Install the tools

- JDK 17
- The Android SDK, with these packages (Android Studio's SDK Manager has them too):

  ```bash
  sdkmanager "platform-tools" "platforms;android-35" "build-tools;35.0.0" \
    "cmake;3.31.6" "ndk;29.0.14206865"
  ```

- Rust from [rustup](https://rustup.rs), for the library that reads disc images:

  ```bash
  rustup target add aarch64-linux-android
  ```

Rust from Homebrew or a Linux distribution lacks the Android target. Make sure that rustup's `cargo`
and `rustc` come first in `PATH`.

Then tell the build where they are:

```bash
export ANDROID_HOME="$HOME/Library/Android/sdk"   # Linux: $HOME/Android/Sdk
export ANDROID_NDK_HOME="$ANDROID_HOME/ndk/29.0.14206865"
export JAVA_HOME="..."                            # JDK 17
```

## 2. Build the APK

```bash
git submodule update --init --recursive
cd platforms/android
./gradlew :app:assembleDebug
```

Gradle runs CMake itself. The first build downloads and compiles Aurora's dependencies. The result is
`app/build/outputs/apk/debug/app-debug.apk`; its native code is optimised although it is a debug APK.

`assembleRelease` makes an unsigned APK, which has to be signed with your own key before it installs.

### Only the native library

This is quicker for finding compile errors:

```bash
cmake --preset android-arm64-relwithdebinfo
cmake --build --preset android-arm64-relwithdebinfo
```

## 3. Install it

Turn on *USB debugging* in the device's developer options, connect it, and run:

```bash
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

Without a cable, copy the APK to the device, open it in a file manager, and allow that app to install
unknown apps.

## 4. Add the disc image

On its first launch the app asks for an `.rvz`, `.iso` or `.wbfs` image of your own disc. Android does not let
the game open the chosen file directly, so the app copies it into its own storage. It needs as much
free space as the image; you can delete the original afterwards.

To choose another image later, close the game, hold the app's icon and tap **Change disc**.

You can also copy the image from a PC. Launch the app once, so that its folder exists, close it, and
run:

```bash
adb push game.rvz /sdcard/Android/data/org.thenextstory/files/disc/
```

## Files

All are in `Android/data/org.thenextstory/files/`. **Uninstalling the app deletes them, saves included.**

| Path | Contents |
|------|----------|
| `disc/` | The disc image (`TNS_DISC_IMAGE`) |
| `saves/` | Saved games (`TNS_SAVE_DIR`) |
| `tns.ini` | The settings, made on the first run. The comments in it explain them |
| `texture_packs/` | Texture packs, unless `texture_pack_dir` names another folder |
| `screenshots/` | The pictures that F12 on a keyboard saves |
| `tns.log` | The game's output in its last run |

```bash
adb pull /sdcard/Android/data/org.thenextstory/files/saves        # back up the saves
adb pull /sdcard/Android/data/org.thenextstory/files/tns.log
adb logcat -s SDL TheNextStoryActivity AndroidRuntime DEBUG         # Java errors and native crashes
```

## How it fits together

- `CMakeLists.txt` includes `cmake/Android.cmake` for Android. There the target `TheNextStory` is the
  shared library `libmain.so`, made of the same parts as the executable of the other systems.
- `app/src/main/java/org/libsdl/app` is from the SDL release that Aurora pins (3.4.20), with Aurora's
  patches. SDL refuses to start when it does not match the library. CMake warns if they differ; then
  run `scripts/sync-sdl-java.sh`.
- `AuroraSurface` is compiled from `extern/aurora/platforms/android/java`.
