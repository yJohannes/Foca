# Release checklist

Everything to do for a release, in order. Copy the list into an issue or a note and tick it off.

## 1. Code

- [ ] Every feature branch is merged into `dev`, and the working tree is clean.
- [ ] The overlay and its tests build in Debug and Release without warnings, and every test passes. The commands are in `CLAUDE.md`.
- [ ] The settings app's tests pass, and the app builds in Debug and Release without warnings.
- [ ] The version is raised in `Foca.Package/Package.appxmanifest` and `Foca.Overlay/Foca.Overlay.rc` (`Version="1.0.0.0"` for the first release). The Store needs a higher version for every update, and the last number must stay 0.
- [ ] `CHANGELOG.md` has the new version and what changed in it.
- [ ] `Foca.Package/THIRD-PARTY-NOTICES.txt` and `Foca.Gui/src/Services/Libraries.cs` list every library in use.
- [ ] A license is chosen for Foca itself, if the code will be public.

## 2. Package

- [ ] Build the Store package in Release: in Visual Studio, right-click `Foca.Package` > **Publish** > **Create App Packages** > **Microsoft Store**, for x64.
- [ ] Run the **Windows App Certification Kit** on it, when Visual Studio offers to, and fix every failure.
- [ ] Keep the `.pdb` files of this build, with the version in the folder name. A crash dump can only be read with the `.pdb` files of the exact build that crashed.

## 3. Test on clean PCs

Install the package from step 2 on a Windows 10 PC (version 1809 or newer) and on a Windows 11 PC that have never had Foca. A virtual machine is fine. On each:

- [ ] Opening Foca starts the dimming, and the window you use stays bright.
- [ ] Clicking another window moves the dimming. Ctrl + Shift + click adds a window to the layer, and clicking it again takes it out. Ctrl + Shift + right-click splits a layer.
- [ ] Ctrl + Shift + click on a link in the browser you're using opens it in a new tab. With the dimming turned off, it does so in any window.
- [ ] The dimming fades in and out, and the **Fade animation** switch turns the fade off.
- [ ] Solid, Acrylic and Blur all work, in light and in dark mode.
- [ ] Ctrl + Alt + T turns the dimming on and off, and Ctrl + Alt + Q quits the overlay. Changing both shortcuts works.
- [ ] With every window minimized, nothing is dimmed.
- [ ] On a second screen, if there is one: each screen works on its own, and a screen that is turned off on the Dimming page isn't dimmed.
- [ ] Both languages, English and Finnish, with no missing or cut-off texts.
- [ ] **Launch on startup** starts the overlay after signing out and in, and turning it off stops that.
- [ ] **Start dimming when Foca opens** turned off: opening Foca doesn't start the dimming.
- [ ] Getting started opens and closes, and its switch on the System page hides it.
- [ ] Quitting from the tray icon closes both programs.
- [ ] Export, import and reset of the settings work.
- [ ] **Open save folder** shows the settings, the logs and an empty `CrashDumps` folder.
- [ ] Uninstalling removes Foca from the Start menu and deletes the settings, logs and crash dumps.

## 4. Store listing

In Partner Center, for the app you have already reserved:

- [ ] Description, short description and product features, in English and Finnish, from `docs/store/description-en.txt` and `description-fi.txt`.
- [ ] Screenshots at 1920 × 1080 or larger, in both languages: the dimming in use, a layer of two windows, and the settings app.
- [ ] The privacy policy, from `docs/store/privacy-policy.md`, on a public web page, and its address in the listing. Update the "Last updated" date if the text changed.
- [ ] A support contact: an email address or a web page.
- [ ] The explanation for the `runFullTrust` capability, from `docs/store/runfulltrust.txt`.
- [ ] Age rating questionnaire, category (Productivity) and price.
- [ ] Upload the package from step 2 and submit.

## 5. After it's published

- [ ] Install Foca from the Store on one PC and check that it starts and dims.
- [ ] Merge `dev` into `main` and push it. GitHub then builds the version, tags it and makes a release. Don't tag it yourself:

  ```bash
  git checkout main
  git merge dev
  git push origin main
  git checkout dev
  ```
- [ ] Check that the release is on GitHub, and see the **Actions** tab if it isn't. Its package is signed with its own certificate, so it isn't the one for the Store.
- [ ] Watch the crash reports in Partner Center for the first days.
