# Firmware downloads

[Installation](../README.md) · [Русский](README_RU.md)

Run `./site/serve.sh` from the repository root and open http://127.0.0.1:8799 in Chromium. WebHID requires HTTPS or localhost. Windows users need the desktop launcher to switch from runtime to DFU.

The site validates record checksums, application addresses and CRC before exporting Intel HEX. Direct browser writes are disabled after failures following erase.

Run `node site/tools/test_hub.cjs` to check the images and simulated ID responses. This does not exercise the USB transport. Build the static directory with `bash site/tools/build_site.sh`.

## Mirrors

[Workers](https://star03-hub.akmoy44.workers.dev/) and [Pages](https://star03-hub.pages.dev/) host separate copies of the site. Deploy with `bash site/tools/deploy_site.sh` and `bash site/tools/deploy_worker.sh`. If neither host is reachable, serve a local checkout as described above.
