# NativeOverlay

Windows 11 x64, C++20, Win32 and WebView2. The two service buttons open ChatGPT and Gemini. The application uses each site's own account session and composer. No AI API keys are needed.

## Build and run

Install Visual Studio 2022 Build Tools with Desktop development with C++, a recent Windows SDK, CMake 3.24+, Git and Microsoft Edge WebView2 Evergreen Runtime. Use a Developer PowerShell for VS 2022 in this directory. For an existing vcpkg checkout skip the first two commands and adjust VCPKG_ROOT.

```powershell
git clone https://github.com/microsoft/vcpkg.git "$HOME\vcpkg"
& "$HOME\vcpkg\bootstrap-vcpkg.bat"
$env:VCPKG_ROOT = "$HOME\vcpkg"
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows
cmake --build build --config Release --parallel 2
& ".\build\Release\NativeOverlay.exe"
```

The first configure needs access to GitHub, NuGet and vcpkg download hosts and a writable vcpkg installation. On failure, check build/vcpkg-manifest-install.log. Keep the whole Release directory together, including DLLs and the HTML, JavaScript and JSON files. Save changes to shortcuts.json in the project before rebuilding because post-build copying can replace runtime edits.

## Use

Enable the Windows mobile hotspot before launch. The 900 × 650 window starts on the monitor under the pointer, reduced as necessary to fit its work area. Drag the middle of the top bar to move. Drag a corner to resize. After inline confirmation, Services closes the current view and returns to the chooser. The circular arrow recreates the selected view at its home page. The × exits. There is no taskbar or tray entry.

Choose a site, sign in, allow microphone access when prompted and open a chat with an editable prompt. Use English site labels for the supplied selectors. The browser profile persists under %LOCALAPPDATA%\NativeOverlay\Profile. Authentication requiring pop-ups, other domains or a system browser may fail. No site automation runs on sign-in origins. Only use the remote when the intended chat is active.

## Keyboard remote

Start build-vs/Release/Keyboard/NativeOverlay.exe or extract the portable ZIP. Close older versions first. Refresh the phone controller. All keyboard commands are local and work independently of the hotspot.

Use Ctrl+Alt+K or click Remote OFF in the toolbar to arm the keyboard remote. Turn it off before typing in other applications. While armed, Shift-letter combinations take over those keys across applications when Windows grants global registration. If you see Focused keys only, activate the overlay first. Check the visibility shortcut before hiding.

| Default | Action |
|---|---|
| Ctrl+Alt+K / Ctrl+Alt+O | Toggle keyboard remote / Tools |
| Ctrl+Alt+H / Ctrl+Alt+X | Emergency hide / cancel exit |
| Ctrl+Alt+W | Local Whisper if compiled with speech |
| Shift+T | Enter the visible Typing ON field |
| Shift+Esc / Shift+Enter | Leave draft unsent / send |
| Shift+L / Shift+S / Shift+C | Listen / screenshot / clear |
| Shift+wheel or two-finger scroll | Scroll the chat when the driver sends wheel events |
| Shift+PageUp or PageDown | Scroll by one step |
| Shift+arrows | Move |
| Ctrl+Shift+arrows | Resize |
| Shift+Space / Shift+M | Toggle visibility / click-through |
| Ctrl+Alt+Up / Ctrl+Alt+Down | Change opacity |

Choose a service, arm Remote and press Shift+T. Wait for the green Typing ON strip before typing. Windows temporarily reserves standard letter, number and punctuation keys, Space, Backspace, Enter and Ctrl+V during the session. No overlay textbox is created. Other shortcuts, IMEs and unregistered keys can still reach the foreground app. Shift+Enter submits and resets the laptop buffer. Ask AI from the phone resets it too. Shift+Esc keeps the unsent draft. Switching foreground windows, hiding, or inactivity ends the session. Do not enter sensitive text during this mode. If Windows blocks a required binding, typing does not start.

Choose Tools from the chooser or use Ctrl+Alt+O. Click a binding to record it, + to add an alternate, or Off to remove bindings. For the scroll modifier, press one modifier. Previous and Next change pages. Save applies changes immediately beside the executable. Back discards unsaved edits. Defaults restores the bundled configuration after Save. Keyboard remote and Exit typing require bindings. Settings includes timing in milliseconds for phone hold and repeat, seconds for timeout and countdown, pixels for movement and resizing, and percentages for opacity and scroll sensitivity. Keep all JSON files with the executable.

The bar identifies Phone, Global or Inside scrolling. Phone and global commands target the center of the embedded document and pass unused distance to ancestors. No system-wide mouse or keyboard injection is used. Native site scrolling remains available. Site controls can change, especially dictation confirmation. If the bar shows Check draft, verify the website before retrying. Send clicked means a DOM click was attempted, not delivery confirmation. Empty remote input leaves the existing prompt intact. Nonempty input appends to it. Stop & Send beside Listen ignores the phone textbox and submits the current site draft. Text Send and Ask appends the phone text. The phone retains the typed text, so clear it manually before sending just a transcript.

## Phone and firewall

1. Open Windows Settings → Network & internet → Mobile hotspot, share over Wi-Fi and connect the phone to that hotspot. Run ipconfig to check the adapter. The preferred IPv4 address is 192.168.137.1. Fallback is an active Wi-Fi Direct adapter at 192.168.x.1. With neither present, the server stays offline. Restart after enabling or changing the hotspot.
2. Click Copy phone and transfer the clipboard URL privately to your phone. Bookmark it. The path is /c/ followed by a random 16-character key saved in %LOCALAPPDATA%\NativeOverlay\phone-control-key. The key stays the same across restarts. The host changes if the adapter address changes.
3. If blocked, run the following in an elevated PowerShell from the project folder. Adjust the address and subnet to match your hotspot. Only add this rule on a trusted hotspot.

```powershell
New-NetFirewallRule -DisplayName "NativeOverlay hotspot" -Direction Inbound -Action Allow -Protocol TCP -LocalPort 8765 -LocalAddress 192.168.137.1 -RemoteAddress 192.168.137.0/24 -Program (Resolve-Path ".\build\Release\NativeOverlay.exe").Path
```

Remove the rule with `Remove-NetFirewallRule -DisplayName "NativeOverlay hotspot"`. Never forward port 8765 to the internet. HTTP and WebSocket traffic is unencrypted. Anyone with the link and network access can control the overlay, including starting dictation. To revoke it, exit the application, delete the key file and restart. No audio, cookies, passwords or prompts are written to application logs. Normal browser storage, clipboard history and site data retention still apply.

The page uses a persistent socket with heartbeat and reconnect. WebSocket messages are limited to 8 KiB including JSON. After disconnection, verify the draft before resending. Commands are not replayed.

## Optional offline dictation

Reconfigure using the same generator and toolchain with `-DLOCAL_WHISPER=ON`, then rebuild. Put a whisper.cpp compatible English ggml model such as ggml-base.en.bin at %LOCALAPPDATA%\NativeOverlay\model.bin. Allow desktop microphone access in Windows privacy settings. This mode uses the default recording device, 16 kHz mono PCM and CPU transcription. Stop before two minutes or the recording is discarded. Audio stays in memory. Sending submits the resulting text to the selected service. Native site dictation uses that site's own audio processing. Emergency hide discards pending results, but a running CPU transcription may finish in the background.

## Privacy and verification

The window requests WDA_EXCLUDEFROMCAPTURE. An orange lower edge indicates the call failed. Capture behavior depends on Windows and the capture tool. Test the actual sharing application before relying on exclusion. NativeOverlay does not take screenshots or issue screenshot notifications. It cannot suppress notifications from Windows or other applications.

Run the following from Developer PowerShell with Node.js installed for the script checks.

```powershell
node test.cjs
node phone_test.cjs
cl /nologo /std:c++20 /EHsc geometry_test.cpp user32.lib
.\geometry_test.exe
```

The tests use simulated DOM and socket events plus native geometry assertions. For integration testing, check both services with a disposable draft, test each mic permission, verify the original draft survives an empty phone send, and check scrolling with a different foreground application. Lock and wake the phone, toggle hotspot Wi-Fi, switch services mid-scroll, and verify emergency hide during recording. Test capture exclusion, resizing, pass-through, sign-in and renderer recovery on the target PC. Site selectors are isolated in chatgpt.js and gemini.js. The common timing, insertion and scrolling logic lives in bridge.js.



## Remote build

Swipe to scroll. Tap or hold Width and Height controls to resize. Click-through toggles mouse pass-through. Screenshot captures the entire monitor containing the visible overlay and attempts to attach it to the selected chat. During dictation, it holds the image in memory until dictation ends. Stop & Send submits the draft, including an image-only draft. Check the site preview before submission. The service can receive the image as soon as it is attached. Keep the phone URL private and use only a trusted hotspot.

WheelPlus release: with Remote ON, including during typing, hold the scroll modifier and scroll vertically. Wheel handling runs separately from the UI. Idle hooks renew automatically and a stalled WebView2 callback times out after two seconds. Shift+PageUp and Shift+PageDown remain available.

Shift + equals and numeric keypad plus enter + in typing mode. Wheel ready indicates the modifier is down. Scrolling indicates input received. Raw Input fallback may also scroll the focused application.
Touchpad build: turn Remote ON and hold Shift before placing two fingers on the pad. Scroll ready means the modifier is recognized. Scroll: Touchpad means direct contact input. Scroll: Keyboard means wheel input. Raw input does not suppress native scrolling in other applications.

## Sarvam live transcription

Run the Sarvam build and open Tools > Settings. Use Next to find Whisper Backend. Set it to Sarvam and click Save. Click the Sarvam Key row and enter your subscription key in the Windows Password field. The key saves immediately to Windows Credential Manager. It is never written to the settings JSON.

Sarvam Model defaults to saaras:v4. Sarvam Language defaults to en-IN and also supports hi-IN and auto. Sarvam Stream switches between balanced and fast. Sarvam Lookback defaults to 4 seconds and accepts 0 to 15 seconds. Sarvam Limit sets the maximum live session duration in seconds. Save applies changes to subsequent recordings.

With Sarvam selected and the overlay visible on ChatGPT or Gemini, the microphone keeps the lookback window in memory. Mic buffer ON indicates that it is recording. Give it four seconds to fill the default buffer. Press the configured Local Whisper hotkey to send the buffered audio and continue streaming live. The textbox updates through the same draft command as keyboard typing. Press the hotkey again to finish into a draft, or use Ask AI to finalize and send. The Local backend retains the existing Whisper behavior. Hide the overlay or switch the backend to Local to stop the microphone buffer.

Sarvam processes streamed audio online and may charge for usage. It needs internet access and a subscription key. It does not need CUDA or an NVIDIA GPU.
