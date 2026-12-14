# Web flasher

[Installation](../README.md) · [Русский](README_RU.md)

Run `./site/serve.sh` from the repository root and open http://127.0.0.1:8799 in Chromium. WebHID requires HTTPS or localhost. Windows users need the desktop launcher to switch from runtime to DFU.

The page decodes Intel HEX records from `firmware/*.b64`. Before erasing it checks record checksums, contiguous application addresses, image CRC and the four chip ID bytes via READ_CRC. It verifies the application CRC again before finalizing.

Run `node tools/test_hub.cjs` to check the images and simulated ID responses. This does not exercise the USB transport. Build the static directory with `bash tools/build_site.sh`.
