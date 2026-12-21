<h1 align="center">Qt <s>Quick</s> Kickstart</h1>

<p align="center">Building a Qt Quick app is more than writing QML. Explore the architecture, practices and tools that take an application from idea to release.</p>

<p align="center">
  <img width="1086" alt="Sketchbook canvas with a triangle and a rectangle" src="https://github.com/user-attachments/assets/317e53ad-baaa-48ea-90f7-dcb4f6be9521" />
</p>

<p align="center">
  <a href="https://github.com/deeedob/qt-kickstart/actions/workflows/ci.yml?query=event%3Apull_request"><img alt="PR CI" src="https://github.com/deeedob/qt-kickstart/actions/workflows/ci.yml/badge.svg?event=pull_request" /></a>
  <a href="https://github.com/deeedob/qt-kickstart/actions/workflows/docs.yml"><img alt="Guide" src="https://github.com/deeedob/qt-kickstart/actions/workflows/docs.yml/badge.svg?branch=main&amp;event=push" /></a>
  <a href="https://github.com/deeedob/qt-kickstart/actions/workflows/release.yml"><img alt="Release packages" src="https://github.com/deeedob/qt-kickstart/actions/workflows/release.yml/badge.svg?branch=main&amp;event=workflow_dispatch" /></a>
</p>

<p align="center">
  <a href="https://deeedob.github.io/qt-kickstart/"><img src="docs/images/read-guide.svg" width="222" height="64" alt="Read the Qt Kickstart guide" /></a>
</p>

Qt Kickstart brings together a guide and a template for building Qt Quick applications with C++. The guide explains the ideas behind the project, from organizing code and connecting C++ to QML to testing, CI and packaging. The template gives you a working application to explore and adapt.

That application is **Sketchbook**, a small drawing app. It gives the guide a concrete example to work with and gives you a starting point for your own project.

It also includes things many applications need, such as light and dark themes, translations and persistent settings. Try Sketchbook with a release package for macOS, Windows, Linux or Android:

<p align="center">
  <img src="docs/images/download.svg" width="200" height="64" alt="macOS, Windows, Linux and Android" /><br />
  <a href="https://github.com/deeedob/qt-kickstart/releases/latest"><img src="https://img.shields.io/github/v/release/deeedob/qt-kickstart?label=Download&amp;style=for-the-badge&amp;labelColor=20212d&amp;color=676195" alt="Download the latest Sketchbook release" /></a>
</p>

## Start here

You need CMake 3.31, Ninja and a C++23 compiler. Install Qt 6.12 or let vcpkg build it for you. First, clone the repository with its dependencies:

```sh
git clone --recurse-submodules https://github.com/deeedob/qt-kickstart.git
cd qt-kickstart
```

**Choose your Qt installation:**

- **Qt in a standard system location:** no extra setup needed.
- **Qt installed elsewhere:** point `Qt6_ROOT` at your kit, for example on macOS:

  ```sh
  export Qt6_ROOT="$HOME/Qt/6.12.0/macos"
  ```

- **Build Qt with vcpkg instead:**

  ```sh
  cmake --preset dev -DAPP_USE_VCPKG_QT=ON
  ```

Now build, run the tests and start Sketchbook:

```sh
cmake --workflow --preset dev
cmake --build --preset dev -t run
```

The first build with vcpkg takes longer because it builds Qt. Your choice of Qt source is saved in the build directory.

### Android

The Android build needs the Android SDK, NDK `30.0.16248370` (the one Qt 6.12 is built with) and JDK 17. Point these variables at them, and at Qt for Android with its matching desktop Qt, or add `-DAPP_USE_VCPKG_QT=ON` to let vcpkg build both:

```sh
export ANDROID_HOME=~/Android/sdk ANDROID_NDK_ROOT=~/Android/sdk/ndk/30.0.16248370
export JAVA_HOME=/path/to/jdk-17
export Qt6_ROOT_ANDROID=~/Qt/6.12.1/android_arm64_v8a QT_HOST_PATH=~/Qt/6.12.1/macos
cmake --workflow --preset dev                          # builds the host's app_icon_generator
cmake --workflow --preset android                      # APK and App Bundle in build/android
```

To sign, set `QT_ANDROID_KEYSTORE_PATH`, `QT_ANDROID_KEYSTORE_ALIAS`, `QT_ANDROID_KEYSTORE_STORE_PASS` and `QT_ANDROID_KEYSTORE_KEY_PASS`, and configure with `-DQT_ANDROID_SIGN_APK=ON -DQT_ANDROID_SIGN_AAB=ON`. The release workflow does this with the repository secrets named in `.github/workflows/android.yml`.

## Make it yours

Use this repository as a GitHub template, then run:

```sh
python3 tools/make-it-yours/make_it_yours.py
```

The script renames the application and project details. See [Customization](docs/customization.md)
to replace the application icon. The guide covers the reasoning,
from QML and C++ boundaries through tests, checks, and releases.

GitHub copies workflows, not branch rules. The script can enable rebase-only pull
requests, required checks and immutable releases. Push your changes to a topic
branch and open a pull request to start CI.

## License

[MIT-0](LICENSE) applies to this template. Bundled third-party files retain the licenses
listed in [REUSE.toml](REUSE.toml).
