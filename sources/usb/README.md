# 3080-Unlock-ReBAR-USB

Combined USB package for **nv-uefi-unlocker tensor/FP32-accumulation unlock + working ReBAR** on modded RTX 3080 20GB cards without having to flash the BIOS on Windows 11. 

This is more of a "proof-of-concept" if anything; while it has been proven to work, it's also not guaranteed to be universal across all setups let alone Intel vs AMD motherboards. The primary reason this was made was because AMD motherboards from AGESA 1.2.0.0 onwards block the flashing of modified BIOS firmware. If you have Intel or have the ability to downgrade to pre-AGESA 1.2.0.0, you may be interested in [NV_30_DXE](https://github.com/favabean13/NV_30_DXE) and [nv-uefi-unlocker](https://github.com/physicsdolphin/nv-uefi-unlocker) instead, of which this repo gives most of its credit to.

Prerequisites:
- Windows 11. This is not meant for Linux.
- The BIOS must already have ReBAR support and Above 4G Decoding enabled.
- Secure Boot must be turned off.
- Fast Startup must be turned off in Windows.
- Your 3080 20GB must have the PCI ID 10DE:2206 and Subsystem ID 146D:10DE (PCI\VEN_10DE&DEV_2206&SUBSYS_146D10DE). If yours differs, you will have to modify the source and build it manually.
- USB drive with at least 2GB formatted as FAT32 and MBR
- Visual C++ Redistributable x64 for Nvidia's firmware extraction

Quick note:
- If you use Sleep or Hibernate specifically, this script **does not work** and will require a hard reboot when trying to wake the computer back up.

## Contents

- [Create the USB files (Windows)](#create-the-usb-files-windows)
- [Compatibility / limits](#compatibility--limits)
- [Tested / untested](#tested--untested)
- [How it works and optional building from source](sources/docs/how-it-works.md) 
- [Credits/licenses](THIRD-PARTY-NOTICES.md)
- [Optional ReBAR logging](#optional-rebar-logging)
- [Simple benchmark](sources/docs/simple-benchmark.md)
- [Very obvious AI disclaimer](#very-obvious-AI-disclaimer)
---

## Create the USB files (Windows)

1. Download/extract this repository. Run **run.bat** 
    - Alternatively, run it directly in PowerShell: `powershell -NoProfile -ExecutionPolicy Bypass -File .\make-usbroot.ps1`
    

2. Copy the **contents of `usbroot/`** to a USB drive formatted with FAT32 and MBR (uses around 350MB). The script never installs to a disk or changes boot entries.
3. Save your work, fully shut down and select the UEFI USB in the boot menu. At the ReBAR menu, **tap B once and release it**. Wait for the separate tensor prompt, then **press Enter**. Pressing B at that second prompt cancels the tensor operation. If the first menu says B is disabled, this boot will skip the resize. Your screen may go black for a few seconds during the resize before Windows starts.
4. To confirm if ReBAR is enabled afterwards, use a program like GPU-Z. Device Manager will also show "Large Memory Range" in the GPU properties.
5. To confirm the tensor unlock worked, run **`sources/tests/tensortest.py`**. You will need PyTorch compiled with CUDA to run it. For a 3080, you should go from around ~59-64 BF16 TFLOPS to ~100+ BF16 TFLOPS after the unlock.

Notes:
- This script does not survive reboots or shutdowns. Every reboot or shutdown will require booting the USB again and following the same steps for the unlocks.
- The script will need the Internet to both download the hash-verified unlocker tool and to download and generate firmware from the Nvidia kernel module 610.43.03, then creates **`usbroot/`**. LLVM and EDK are not necessary for this.

## Compatibility / limits

- Targets **RTX 3080 20GB, NVIDIA device ID `10de:2206`**. Other cards are not supported by the ReBAR stage. The FP32 accumulation unlock only works on Ampere.
- Requires Above 4G Decoding and Re-Size BAR Support enabled, UEFI boot (CSM disabled), Secure Boot disabled, and Fast Startup disabled.
- GPU, bridge, BAR addresses and Windows partition are discovered at boot. Unsupported topology/display/resource checks can disable resizing; "universal" does not guarantee every motherboard works.
- Setup requires Windows PowerShell 5.1+, internet access and space for firmware downloads. Inputs are cached in `.cache/`.
- If boot fails, fully power off and select your normal Windows entry (do not not boot from the USB, use Windows Boot Manager).
- The PC will not wake after sleep or hibernate and will require a hard reboot.
- Driver restarts, updates, and disabling/reenabling the device driver work.
- Loading a modified VBIOS with [nvidia-windows-vbios-vix-loader](https://github.com/Panchovix/nvidia-windows-vbios-vix-loader) works.

## Tested / untested

- Windows 10 is untested.
- So far, it has been tested only on an AMD motherboard, the MSI MS-7E80 / B850 Gaming Plus WiFi 6E with BIOS 1.A41, Ryzen 7 9800X3D, and the 3080 20GB plugged into the PCI_E1 top slot (bottom PCI_E3 slot empty)
- Dual boot setups with Linux are untested. Going through the USB boot should boot into Windows anyways as it detects the EFI partition and folder that Windows is on, however I can't say for sure.
- Nvidia Audio (through HDMI or DisplayPort) is untested.
- Only the 3080 20GB is supported and has been tested. While it is likely also possible for the 4080 32GB to work due to the 32GB BAR1 resize, it would need a lot of modifications to the source of this repo alongside replacing the FP32 accumulation unlock with one that works with Ada (the current one is only for Ampere).
- This automated package uses **nv-uefi-unlocker v2.1.11**. Newer versions of that haven't been tested, however as of writing, the newer versions are unlikely to matter.
- Other USB formats like exFAT and GPT have not been tested. If your USB drive is bigger than 32GB, make a new partition less than 32GB and format it as FAT32. USB 3 and 2 work fine.
- Having multiple GPUs or multiple modded 3080 20GB cards has not been tested. However, you are _probably_ better off just using Linux if you want to make use of multi-GPU setups, especially since the modded P2P driver does not work on Windows anyways.
- **iGPU as the boot display** is experimental in v0.9.1-test. Leave the monitor on the motherboard. When firmware confirms another GPU owns the display, the coordinator cross-checks the 3080's PCI configuration through BAR0 without scanning VRAM. This verifies the programmed addresses and size. Check Windows for driver acceptance. The new check has passed host tests using the 9800X3D layout and still needs a hardware boot. Hybrid graphics remains untested.

## Optional ReBAR logging

- ReBAR file logs and firmware dumps are **disabled by default**. Boot menus and error messages stay visible.
- To enable diagnostics, run `powershell -ExecutionPolicy Bypass -File .\make-usbroot.ps1 -Logging` and replace any existing files on the USB
- Regenerate without `-Logging` and copy the updated files to disable them again. Existing logs are preserved.
- This controls ReBAR diagnostics only. Only necessary for debugging purposes.
- For an iGPU boot, check the newest `RH*.TXT` files for `DISPLAY=OTHER_GPU` and the final resize result. `RESULT=32G_READY_FOR_WINDOWS` means the firmware checks passed. Check Windows and the tensor benchmark separately. The tensor prompt records cancellations in `loader.log`.

## Very obvious AI disclaimer

Pretty much all of the code in here was made by either Claude Opus or ChatGPT Astra, for anyone who's wary of running essentially vibecoded stuff. 

However, I will say that it's _very_ unlikely if not impossible that this can cause any damage to a Windows install or GPU, as it only works if you boot off the USB. The ReBAR fix resizes the PCIe bridge before Windows loads to allow Windows to accept a BAR size over 256MB. Similarly, the FP32 accumulation unlock just makes changes to a hardware register on the GPU that normally is locked after the Nvidia driver and Windows loads (this is also not permanent). At worst, you may boot to a black screen, but rebooting without the USB will fix it. There are no BIOS or VBIOS modifications being made in any step of the process.
