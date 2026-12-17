# PS4 11.02 GoldHEN 2.4b18 — eboot.bin Copier

Automatic PS4 payload (`.bin`) & GoldHEN plugin (`.prx`) that watches `/mnt/sandbox/CUSAXXXXX_000/app0/eboot.bin` when you launch a game and copies `eboot.bin` to `/mnt/sandbox/games`.

## Build via GitHub Actions (No Local PS4 SDK Needed)
1. Push all files from this folder (including `.github/workflows/build-payload.yml`) to GitHub.
2. Open the **Actions** tab in your GitHub repository.
3. Click the latest **Build PS4 11.02 GoldHEN Payload** workflow run.
4. Download **ps4-1102-eboot-copier-bin** (contains `eboot_copier_1102.bin`).

## How to Run on PS4 11.02 (GoldHEN 2.4b18)
1. On PS4, enable **GoldHEN → Server Settings → Enable BinLoader Server** (Port `9090`).
2. From PC or Android (NetCat GUI / Payload Sender), send `eboot_copier_1102.bin` to `<PS4_IP>:9090`.
3. Launch any game — the payload detects `/mnt/sandbox/CUSA*_000/app0/eboot.bin` and copies it to `/mnt/sandbox/games`.

> **Note on `/mnt/sandbox/games`**: `/mnt/sandbox` resides in PS4 temporary/sandbox memory and clears upon reboot. If you ever want permanent storage across reboots, change Destination Directory to `/data/games`.
