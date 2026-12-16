# IMX900 kernel driver for Raspberry Pi

[![Build](https://github.com/Kurokesu/imx900-rpi-driver/actions/workflows/build.yml/badge.svg)](https://github.com/Kurokesu/imx900-rpi-driver/actions/workflows/build.yml)
[![Code style](https://github.com/Kurokesu/imx900-rpi-driver/actions/workflows/code-style.yml/badge.svg)](https://github.com/Kurokesu/imx900-rpi-driver/actions/workflows/code-style.yml)
[![Release](https://img.shields.io/github/v/release/Kurokesu/imx900-rpi-driver)](https://github.com/Kurokesu/imx900-rpi-driver/releases/latest)
[![Kurokesu apt archive](https://img.shields.io/badge/apt-Kurokesu_archive-D70A53?logo=debian)](https://apt.kurokesu.com)
[![RPi OS Bookworm | Trixie](https://img.shields.io/badge/RPi_OS-Bookworm_%7C_Trixie-blue?logo=raspberrypi)](https://www.raspberrypi.com/software/operating-systems/)
[![Kernel 6.12+](https://img.shields.io/badge/kernel-6.12%2B-blue?logo=raspberrypi)](https://github.com/raspberrypi/linux/tree/rpi-6.12.y)

Raspberry Pi kernel driver for Sony IMX900, a 3.2 MP global shutter 1/3.1" CMOS sensor with 2.25 µm pixels.

- Color and mono
- 2-lane and 4-lane MIPI CSI-2 (up to 1485 Mbps/lane)
- 8-bit, 10-bit and 12-bit RAW output
- 2064×1552 @ 104 fps (full resolution)
- 1024×720 @ 349 fps (2×2 binning crop, mono)
- 2064×154 @ 587 fps (1/10 vertical subsampling)
- HCG (High Conversion Gain) mode

![Kurokesu camera modules connected to a Raspberry Pi 5.](https://raw.githubusercontent.com/Kurokesu/imx900-rpi-driver/main/docs/kurokesu-on-pi.jpg)

*IMX900 camera modules are available at [kurokesu.com](https://www.kurokesu.com/item/CAM-CSI)*

## Install

Connect camera to CSI port with Pi powered off.

Update OS and reboot:

```bash
sudo apt update && sudo apt full-upgrade -y
sudo reboot
```

> [!IMPORTANT]
> If driver or camera stack was previously built from source, run one-time cleanup before first apt install. See [migrating from a source install](#migrating-from-a-source-install).

Enable Kurokesu apt archive (skip if already enabled):

```bash
curl -fsSLO https://apt.kurokesu.com/setup.sh
sudo sh setup.sh
```

Install driver and camera stack:

```bash
sudo apt update
sudo apt install -y imx900-rpi-dkms rpicam-apps
```

*With archive enabled, apt resolves Kurokesu `rpicam-apps` and `libcamera` forks with IMX900 support as updates to stock packages. Later updates arrive with regular `apt upgrade`.*

Edit boot configuration:

```bash
sudo nano /boot/firmware/config.txt
```

Make two changes:

1. Find `camera_auto_detect` near the top and set it to `0`:

   ```ini
   camera_auto_detect=0
   ```

2. Add `dtoverlay=imx900` under the `[all]` section at the bottom of the file:

   ```ini
   [all]
   dtoverlay=imx900
   ```

*If camera is connected to cam0 port, use `dtoverlay=imx900,cam0` instead. See [cam0](#cam0).*

Save and exit.

`config.txt` changes take effect after reboot:

```bash
sudo reboot
```

Verify camera is detected:

```bash
rpicam-hello --list-cameras
```

Expected output (varies by lane configuration and sensor variant):

```text
Available cameras
-----------------
0 : imx900 [2064x1552 10-bit MONO] (/base/axi/pcie@1000120000/rp1/i2c@70000/imx900@1a)
    Modes: 'R8' : 2064x154 [586.51 fps - (0, 0)/2064x1552 crop]
                  1024x720 [321.23 fps - (16, 64)/2048x1440 crop]
                  1032x776 [303.49 fps - (0, 0)/2064x1552 crop]
                  1920x1080 [143.41 fps - (72, 240)/1920x1080 crop]
                  2064x1552 [104.21 fps - (0, 0)/2064x1552 crop]
           'R10_CSI2P' : 2064x154 [518.94 fps - (0, 0)/2064x1552 crop]
                         1024x720 [348.92 fps - (16, 64)/2048x1440 crop]
                         1032x776 [330.14 fps - (0, 0)/2064x1552 crop]
                         1920x1080 [154.94 fps - (72, 240)/1920x1080 crop]
                         2064x1552 [87.22 fps - (0, 0)/2064x1552 crop]
           'R12_CSI2P' : 2064x154 [453.72 fps - (0, 0)/2064x1552 crop]
                         1024x720 [264.83 fps - (16, 64)/2048x1440 crop]
                         1032x776 [249.63 fps - (0, 0)/2064x1552 crop]
                         1920x1080 [99.96 fps - (72, 240)/1920x1080 crop]
                         2064x1552 [72.01 fps - (0, 0)/2064x1552 crop]
```

Start live preview:

```bash
rpicam-hello -t 0
```

On headless systems, capture a still image instead:

```bash
rpicam-still -o test.jpg
```

## dtoverlay options

`imx900` overlay supports comma-separated options to override defaults:

| option | description | default |
| --- | --- | --- |
| [`cam0`](#cam0) | Use cam0 port instead of cam1 | cam1 |
| [`4lane`](#4lane) | Use 4-lane MIPI CSI-2 (if wired) | 2 lanes |
| [`always-on`](#always-on) | Keep regulator powered (prevents runtime PM power-off) | off |
| `rotation=<deg>` | Sensor mounting rotation | 0 |
| `orientation=<n>` | Camera orientation (0 front, 1 back, 2 external) | 0 |
| `media-controller=0` | Use legacy unicam driver | on |

### cam0

If camera is connected to cam0 port, append `,cam0`:

```ini
dtoverlay=imx900,cam0
```

### 4lane

To enable 4-lane MIPI CSI-2, append `,4lane`:

```ini
dtoverlay=imx900,4lane
```

> [!WARNING]
> Before using `4lane`, confirm your camera port actually supports 4-lane MIPI CSI. Not all Raspberry Pi models and carrier boards provide 4-lane MIPI CSI on both ports.

### Output formats

| Link frequency | Data rate / lane | Lanes | Bit depth | Width | Height | Max FPS |
| --- | --- | --- | --- | --- | --- | --- |
| **Full resolution** | | | | | | |
| 742.5 MHz | 1485 Mbps | 2 | 8 | 2064 | 1552 | 93.93 fps |
| 742.5 MHz | 1485 Mbps | 2 | 10 | 2064 | 1552 | 77.60 fps |
| 742.5 MHz | 1485 Mbps | 2 | 12 | 2064 | 1552 | 66.23 fps |
| 445.5 MHz | 891 Mbps | 4 | 8 | 2064 | 1552 | 104.21 fps |
| 445.5 MHz | 891 Mbps | 4 | 10 | 2064 | 1552 | 87.22 fps |
| 742.5 MHz | 1485 Mbps | 4 | 12 | 2064 | 1552 | 72.01 fps |
| **Full HD 1080p (sensor crop)** | | | | | | |
| 742.5 MHz | 1485 Mbps | 2 | 8 | 1920 | 1080 | 129.57 fps |
| 742.5 MHz | 1485 Mbps | 2 | 10 | 1920 | 1080 | 107.52 fps |
| 742.5 MHz | 1485 Mbps | 2 | 12 | 1920 | 1080 | 92.00 fps |
| 445.5 MHz | 891 Mbps | 4 | 8 | 1920 | 1080 | 143.41 fps |
| 594 MHz | 1188 Mbps | 4 | 10 | 1920 | 1080 | 154.94 fps |
| 742.5 MHz | 1485 Mbps | 4 | 12 | 1920 | 1080 | 99.96 fps |
| **1032×776 (1/2 subsampling, color)** | | | | | | |
| 742.5 MHz | 1485 Mbps | 2 | 8 | 1032 | 776 | 229.2 fps |
| 742.5 MHz | 1485 Mbps | 2 | 10 | 1032 | 776 | 215.5 fps |
| 742.5 MHz | 1485 Mbps | 2 | 12 | 1032 | 776 | 136.6 fps |
| 742.5 MHz | 1485 Mbps | 4 | 8 | 1032 | 776 | 229.2 fps |
| 742.5 MHz | 1485 Mbps | 4 | 10 | 1032 | 776 | 215.5 fps |
| 742.5 MHz | 1485 Mbps | 4 | 12 | 1032 | 776 | 136.6 fps |
| **1032×776 (1/2 subsampling, mono)** | | | | | | |
| 742.5 MHz | 1485 Mbps | 2 | 8 | 1032 | 776 | 289.60 fps |
| 742.5 MHz | 1485 Mbps | 2 | 10 | 1032 | 776 | 249.63 fps |
| 742.5 MHz | 1485 Mbps | 2 | 12 | 1032 | 776 | 218.63 fps |
| 445.5 MHz | 891 Mbps | 4 | 8 | 1032 | 776 | 303.49 fps |
| 594 MHz | 1188 Mbps | 4 | 10 | 1032 | 776 | 330.14 fps |
| 742.5 MHz | 1485 Mbps | 4 | 12 | 1032 | 776 | 249.63 fps |
| **2064×154 (1/10 vertical subsampling)** | | | | | | |
| 742.5 MHz | 1485 Mbps | 2 | 8 | 2064 | 154 | 544.66 fps |
| 742.5 MHz | 1485 Mbps | 2 | 10 | 2064 | 154 | 475.51 fps |
| 742.5 MHz | 1485 Mbps | 2 | 12 | 2064 | 154 | 426.62 fps |
| 445.5 MHz | 891 Mbps | 4 | 8 | 2064 | 154 | 586.51 fps |
| 445.5 MHz | 891 Mbps | 4 | 10 | 2064 | 154 | 518.94 fps |
| 742.5 MHz | 1485 Mbps | 4 | 12 | 2064 | 154 | 453.72 fps |
| **1024×720 (2×2 binning crop, mono only)** | | | | | | |
| 742.5 MHz | 1485 Mbps | 2 | 8 | 1024 | 720 | 306.65 fps |
| 742.5 MHz | 1485 Mbps | 2 | 10 | 1024 | 720 | 264.83 fps |
| 742.5 MHz | 1485 Mbps | 2 | 12 | 1024 | 720 | 232.34 fps |
| 445.5 MHz | 891 Mbps | 4 | 8 | 1024 | 720 | 321.23 fps |
| 594 MHz | 1188 Mbps | 4 | 10 | 1024 | 720 | 348.92 fps |
| 742.5 MHz | 1485 Mbps | 4 | 12 | 1024 | 720 | 264.83 fps |

> [!NOTE]
> 1/10 vertical subsampling reads every tenth row across full sensor height. Image is squashed 10:1 vertically.

> [!TIP]
> Options can be combined. Example (cam0, 4-lane):
>
> ```ini
> dtoverlay=imx900,cam0,4lane
> ```

### always-on

`always-on` keeps camera regulator permanently enabled, preventing kernel from powering off sensor during runtime PM suspend.

```ini
dtoverlay=imx900,always-on
```

## HCG mode

IMX900 supports High Conversion Gain (HCG) mode. Default is Low Conversion Gain (LCG). Sony specifies HCG at about 2.9 times LCG conversion efficiency.

Enable HCG:

```bash
echo 1 | sudo tee /sys/module/imx900/parameters/hcg_mode
```

Switch back to LCG:

```bash
echo 0 | sudo tee /sys/module/imx900/parameters/hcg_mode
```

New value applies at next stream start. In HCG mode, minimum analog gain rises from 0 dB to 3 dB.

> [!NOTE]
> Module parameter is global: in a multi-camera setup it applies to all IMX900 sensors.

## Build from source

Install required tools:

```bash
sudo apt install -y git
sudo apt install -y --no-install-recommends dkms
```

Clone this repository:

```bash
cd ~
git clone https://github.com/Kurokesu/imx900-rpi-driver.git
cd imx900-rpi-driver/
```

If driver was installed from apt archive previously, remove it first:

```bash
sudo apt remove imx900-rpi-dkms
```

Run install script:

```bash
sudo ./install.sh
```

Camera stack, boot configuration and verification follow [Install](#install). Skip `imx900-rpi-dkms` there, only `rpicam-apps` is needed. To build `libcamera` and `rpicam-apps` from source as well, see [libcamera/BUILDING.md](https://github.com/Kurokesu/libcamera/blob/kurokesu/BUILDING.md).

Run uninstall script to remove driver:

```bash
sudo ./uninstall.sh
```

*`uninstall.sh` removes every `imx900` version installed from source.*

Remove `dtoverlay=imx900` from `/boot/firmware/config.txt`, then reboot.

## Migrating from a source install

One-time cleanup before first apt install.

Remove `imx900` driver installed from source:

```bash
cd ~/imx900-rpi-driver
git pull
sudo ./uninstall.sh
```

Source-built `libcamera` and `rpicam-apps` install to `/usr/local` and shadow packaged binaries. Remove them:

> [!WARNING]
> Command below deletes everything under `/usr/local` with `libcamera`, `rpicam` or `libpisp` in its name, including custom scripts or files named after them.

```bash
sudo find /usr/local -depth \( -name '*libcamera*' -o -name '*rpicam*' -o -name '*libpisp*' \) -exec rm -rf {} +
```

Cleanup complete. Continue with [install steps](#install).

## Special thanks

- [FRAMOS](https://www.framos.com/) for [`fr_imx900`](https://github.com/framosimaging/framos-rpi-drivers/blob/framos_20250916/drivers/fr_imx900.c) used as basis for this driver.
