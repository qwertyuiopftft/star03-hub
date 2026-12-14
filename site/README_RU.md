# Веб-флешер

[Установка](../README_RU.md) · [English](README.md)

Из корня проекта запустите `./site/serve.sh` и откройте http://127.0.0.1:8799 в Chromium. Для WebHID нужен HTTPS или localhost. В Windows для перехода в DFU используйте настольный загрузчик.

Перед стиранием приложение проверяет адреса и контрольные суммы записей Intel HEX, CRC образа и четыре байта кода чипа. После записи оно сверяет CRC на устройстве.

Команда `node tools/test_hub.cjs` проверяет образы и имитирует ответы чипа. Для проверки USB нужен планшет.

## Если сайт не открывается

[Workers](https://star03-hub.akmoy44.workers.dev/) и [Pages](https://star03-hub.pages.dev/) хранят отдельные копии. Если оба домена недоступны, скачайте [архив сайта](https://star03-hub.akmoy44.workers.dev/downloads/star03-offline.zip) через другую сеть. Распакуйте его и запустите `start.bat` в Windows или `python3 serve_local.py` в Linux.
