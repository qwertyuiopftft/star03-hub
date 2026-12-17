(() => {
  "use strict";

  const VENDOR_ID = 0x28bd;
  const RUNTIME_PID = 0x0907;
  const DFU_PID = 0x1227;
  const APP_BASE = 0x9d006000;
  const APP_SIZE = 0x19000;
  // The resident bootloader receives unnumbered 64-byte HID reports.
  const REPORT_SIZE = 64;
  // Vendor firmware string descriptor (same source as xppen-tools info).
  // CFW does not rewrite it; profile/CRC identification needs DFU.
  const FIRMWARE_STRING_INDEX = 4;
  const USB_LANG_EN = 0x0409;
  const SUCCESS_HIDE_MS = 8000;
  const SUCCESS_HIDE_PENDING_MS = 15000;
  const APP_VERSION = "0.5.6";
  const VERSION_POLL_MS = 5 * 60 * 1000;
  // WebUSB cannot claim the tablet's HID interfaces on Windows, so the
  // browser-side DFU entry only works on Linux. Windows users get the native
  // flasher instead.
  const IS_WINDOWS =
    /Windows|Win32|Win64/i.test(navigator.userAgent || "") ||
    (navigator.userAgentData && navigator.userAgentData.platform === "Windows");

  const TRANSLATIONS = {
    en: {
      "hub.revision": "Which tablets are compatible?",
      "check.usb": "Read USB revision",
      "check.match": "Firmware ID matches. Hub checks the chip during installation.",
      "check.win": "Download revision checker · Windows x64",
      "hub.check": "Star 03 V2 and UGEE M708 V2 share a USB ID. Read the firmware ID in normal pen mode. On Windows, run Star03 Check and press Ctrl+C to copy the report. Hub checks the chip before writing. Both codes must match.",
      "hub.driver": "Close the driver before updating. Restart it when the tablet reconnects. Keep your area and rotation. Disable filters to test raw input.",
      "linux.web": "In browser",
      "hub.win": "Download for Windows",
      "film.watch": "Watch installation",
      "film.body": "Choose a profile, check the board and save your current firmware before installing.",
      "backup.list": "Firmware backups on this browser",
      "backup.reading": "Saving current firmware · {n}% · Leave USB connected during restarts.",
      "backup.saved": "HEX saved in this browser. Keep a copy outside the browser.",
      "backup.hub": "A Hub profile is installed. The factory image is no longer on the tablet.",
      "backup.error": "Backup failed. No erase sent.",
      "restore.pick": "Choose HEX backup…",
      "restore.item": "Restore",
      "restore.backup": "Saved HEX backup",
      "restore.note": "Use a backup from this tablet. Connect in normal pen mode, then check the revision before restoring.",
      "restore.run": "Restore backup",
      "restore.confirm": "Erase and restore backup",
      "restore.log": "Backup image: {name} ({crc})",
      "restore.validated": "Backup validated. CRC {crc}.",
      "restore.connect": "Connect the tablet in normal mode first.",
      "restore.errEmpty": "Backup file is empty.",
      "restore.errBig": "Backup file is too large.",
      "restore.errFormat": "Invalid HEX record on line {line}.",
      "restore.errChecksum": "HEX checksum mismatch on line {line}.",
      "restore.errRecord": "Unsupported HEX record on line {line}.",
      "restore.errAddress": "Unexpected address or length on line {line}.",
      "restore.errSize": "Backup does not cover the full 100 KiB application area.",
      "restore.errEof": "Backup is missing the HEX end record.",
      "restore.errTrailing": "Unexpected data after the HEX end record.",
      "restore.errCrc": "Filename CRC does not match the image (CRC {crc}).",
      "film.title": "Installing on Windows",
      "hub.setup": "The x64 app needs WinUSB on the bootloader interface 28BD:1227 MI_00 only. Keep the normal HID driver on 28BD:0907.",
      "hub.stop": "Check the revision first. Stop if the ID is missing or different.",
      "page.title": "Star03 Hub — XP-Pen Star 03 V2 / UGEE M708 V2",
      "top.download": "Download for platform",
      "top.language": "Language",
      "download.soon": "coming soon",
      "empty.title": "XP-Pen Star 03 V2",
      "empty.body": "Star 03 V2 and UGEE M708 V2 with firmware ID UG901_BPU1006_V11. Install directly in Chromium on Linux or use the Windows app.",
      "empty.dfuTitle": "Waiting for bootloader",
      "empty.dfuBody": "The tablet is switching to 28BD:1227.",
      "unsupported.title.browser": "Browser not supported",
      "unsupported.title.https": "HTTPS is required",
      "unsupported.body.browser": "WebHID and WebUSB are unavailable. Open the page in Chrome or Edge.",
      "unsupported.body.https": "WebHID and WebUSB work only over HTTPS. Open the secure URL.",
      "connecting.title": "Waiting for device…",
      "connecting.body": "Select the tablet in the Chrome prompt. If it is missing, close OpenTabletDriver or the XP-Pen driver and reconnect USB.",
      "runtime.title": "Tablet connected",
      "runtime.body": "Select a firmware profile.",
      "dfu.title": "Bootloader detected",
      "dfu.body": "Start in normal pen mode so Hub can read the revision. If a write failed, keep USB connected and save the log.",
      "flashing.title": "Update in progress",
      "flashing.body": "Do not unplug the tablet or close this tab.",
      "done.title": "Update complete",
      "done.body": "The tablet will reconnect automatically.",
      "error.title": "Error",
      "error.body": "Reconnect the tablet and try again.",
      "info.device": "Device",
      "info.usb": "USB",
      "info.mode": "Firmware",
      "info.unknown": "Unknown",
      "info.dfu": "DFU",
      "success.title": "Firmware flashed",
      "success.body.ready": "Profile {profile}. CRC {crc} verified. Tablet is in normal mode.",
      "success.body.reconnecting": "Profile {profile}. CRC {crc} verified. Reconnecting…",
      "success.body.restoreReady": "Backup restored. CRC {crc} verified. Tablet is in normal mode.",
      "success.body.restoreReconnecting": "Backup restored. CRC {crc} verified. Reconnecting…",
      "success.close": "Dismiss notification",
      "info.profile": "Profile",
      "device.bootloaderName": "XP-Pen bootloader",
      "inner.title": "Recovery",
      "inner.body": "Use the bootloader to finish an interrupted update.",
      "inner.button": "Continue update",
      "runtime.enter": "Enter bootloader",
      "runtime.connect": "Already in DFU",
      "runtime.hint": "After switching, select 28BD:1227 in Chrome.",
      "runtime.winNote": "Use the Windows app to enter bootloader mode.",
      "runtime.winDownload": "Download Windows flasher",
      "flash.profileLabel": "Firmware profiles",
      "flash.update": "Download HEX",
      "install.check": "Check tablet",
      "install.confirm": "Erase and install",
      "flash.notice": "Close tablet drivers and keep the pen 5 cm away. D265 uses fast backup. A full read of other versions can take over an hour. Keep this tab open and the computer awake.",
      "flash.disconnect": "Disconnect",
      "status.ready": "Ready.",
      "status.bootloaderReady": "HID channel open.",
      "status.loading": "Loading firmware…",
      "status.writing": "Writing… {n}/{total}",
      "status.crcOk": "CRC verified. Rebooting…",
      "status.success": "Update complete.",
      "status.stopped": "Stopped.",
      "log.connected": "Connected: {name} ({pid})",
      "log.profile": "Profile: {key} ({crc})",
      "log.loaded": "Loaded {bytes} bytes / {records} HEX records / {frames} frames.",
      "log.readStatus": "Reading bootloader status…",
      "log.bootStatus": "Boot status: {value}",
      "log.erase": "Erasing application region…",
      "log.eraseOk": "Erase complete.",
      "log.programming": "Programming {total} frames…",
      "log.program": "Frame {n}/{total}",
      "log.verifyCrc": "Verifying CRC…",
      "log.deviceCrc": "Device CRC {got}, expected {expected}",
      "log.finalize": "FINALIZE sent.",
      "log.error": "Error: {message}",
      "warning.title": "Before flashing",
      "warning.bullet1": "Move the pen 5+ cm away from the surface",
      "warning.bullet2": "Do not disconnect USB",
      "warning.cancel": "Cancel",
      "warning.countdown": "Starting in {n}s",
      "toast.flashCanceled": "Flashing canceled.",
      "connect.device": "Connect tablet",
      "connect.bootloader": "Connect bootloader",
      "connect.again": "Connect again",
      "connect.webhidUnavailable": "Connect device",
      "connect.openHttps": "Connect device",
      "tag.recommended": "default",
      "tag.speed": "fast XY",
      "donate.label": "Support the project",
      "donate.soon": "Donation link coming soon",
      "guide.button": "Setup guide",
      "guide.title": "Setup guide",
      "guide.sub": "Chrome or Edge over HTTPS. Close OpenTabletDriver or the XP-Pen driver if the tablet is not in the browser picker.",
      "guide.windows": "Windows",
      "guide.linux": "Linux",
      "guide.win1": "Check the board revision. Close tablet drivers and connect one tablet.",
      "guide.win2": "WinUSB is required only on 28BD:1227 MI_00 in bootloader mode. Leave normal HID drivers in place.",
      "guide.win3": "Keep the pen at least 5 cm away. Open Star03 Hub, select a profile and click Check tablet.",
      "guide.win4": "Stop if verification fails or the chip ID differs from 0x26A02053.",
      "guide.win5": "Review the profile, click Install firmware and confirm. Keep USB connected and the pen away until restart.",
      "guide.linux1": "Use Chrome or Chromium. If the tablet is missing, run the command below once and reconnect USB.",
      "guide.linux2": "Connect one tablet, choose a profile and click Check tablet. Keep the pen at least 5 cm away.",
      "guide.linux3": "Grant USB access. Choose TABLET again whenever Chrome asks during backup. Confirm the profile and CRC before erasing.",
      "guide.linux4": "Stop OpenTabletDriver while flashing; start it again afterwards.",
      "guide.copy": "Copy command",
      "guide.copied": "Copied",
      "guide.copyManual": "Press Ctrl+C to copy",
      "guide.linuxNote": "The rule is written to /etc/udev/rules.d/70-star03-browser.rules. If you already have a 70-wacom-browser.rules, you can append these lines to it instead.",
      "changelog.open": "What’s new",
      "changelog.title": "What’s new",
      "changelog.release": "Open release",
      "changelog.error": "Could not load the changelog.",
      "update.available": "is available",
      "update.whatsNew": "What’s new",
      "update.close": "Dismiss update",
      "repo.source": "Source on GitHub",
      "modal.close": "Close",
      "modal.title": "Native flasher",
      "modal.sub": "For systems where WebUSB cannot switch the tablet to DFU.",
      "modal.winMeta": "EXE · x64",
      "modal.browserNote": "<strong>Browser flasher:</strong> Chrome/Edge and HTTPS. The OS must allow WebUSB access to HID devices.",
      "modal.manualNote": "<strong>Restore a backup</strong> · Start in normal pen mode. Choose the HEX saved from this tablet and confirm its CRC.",
      "toast.webhidUnavailable": "WebHID unavailable.",
      "toast.usbUnavailable": "Use Chrome or Chromium on Linux, or the Windows app.",
      "toast.windowsDfuUnsupported": "On Windows the browser cannot switch the tablet to DFU. Use the native flasher.",
      "toast.noDevice": "No device selected.",
      "toast.bootloaderNotSelected": "Bootloader not selected.",
      "toast.noBootloader": "Bootloader not selected.",
      "toast.noBootloaderDevice": "Bootloader not selected.",
      "toast.noTablet": "No tablet selected. Click Connect device to try again.",
      "toast.tabletDisconnected": "Tablet disconnected.",
      "toast.disconnected": "Disconnected.",
      "toast.manifestError": "Firmware manifest failed to load. Open the site over HTTP(S).",
      "toast.insecure": "Limited mode.",
      "toast.bootloaderRequested": "Bootloader not found.",
      "toast.updateFailed": "Update failed.",
      "toast.unexpectedPid": "Unexpected product ID: 0x{pid}.",
      "error.couldNotEnterDfu": "Could not enter DFU: {message}",
      "error.wrongInterface": "This HID interface has no 64-byte output report. Reconnect and choose the vendor interface, not the pen or express-key interface.",
      "error.webusbOpen": "Cannot open USB ({message}). Check browser permissions and the Linux setup instructions.",
      "error.crcMismatch": "CRC mismatch: expected {expected}, got {got}. Do not unplug; retry the update.",
      "error.transactionPending": "Another HID request is still running.",
      "error.timeout": "Command {cmd} timed out.",
      "error.firmwareLoad": "Could not load {file}: HTTP {status}.",
      "error.firmwareEmpty": "Firmware file is empty.",
      "error.firmwareTruncated": "Firmware file is truncated.",
    },
    ru: {
      "hub.revision": "Как проверить совместимость?",
      "check.usb": "Прочитать ревизию по USB",
      "check.match": "Код прошивки совпал. При установке Hub проверит чип.",
      "check.win": "Скачать проверку ревизии · Windows x64",
      "hub.check": "У Star 03 V2 и UGEE M708 V2 встречается одинаковый USB ID. Прочитайте код прошивки в обычном режиме пера. В Windows запустите Star03 Check и скопируйте отчёт через Ctrl+C. Hub проверит чип перед записью. Оба кода должны совпасть.",
      "hub.driver": "Перед прошивкой закройте драйвер. Когда планшет снова подключится, запустите его. Сохраните свою область и поворот. Для проверки отключите фильтры.",
      "linux.web": "В браузере",
      "hub.win": "Скачать для Windows",
      "film.watch": "Как установить",
      "film.body": "Как выбрать профиль, проверить плату и сохранить текущую прошивку перед установкой.",
      "backup.list": "Копии прошивок в этом браузере",
      "backup.reading": "Копирование прошивки · {n}% · Не отключайте USB при перезапусках.",
      "backup.saved": "HEX сохранён в браузере. Скачайте копию на диск.",
      "backup.hub": "Уже установлен профиль Hub. Заводской прошивки в планшете больше нет.",
      "backup.error": "Не удалось сохранить копию. Стирание не началось.",
      "restore.pick": "Выбрать HEX-копию…",
      "restore.item": "Восстановить",
      "restore.backup": "Сохранённая HEX-копия",
      "restore.note": "Используйте копию именно этого планшета. Подключите его в обычном режиме и проверьте ревизию перед восстановлением.",
      "restore.run": "Восстановить копию",
      "restore.confirm": "Стереть и восстановить копию",
      "restore.log": "Образ из копии: {name} ({crc})",
      "restore.validated": "Копия проверена. CRC {crc}.",
      "restore.connect": "Сначала подключите планшет в обычном режиме.",
      "restore.errEmpty": "Файл копии пуст.",
      "restore.errBig": "Файл копии слишком большой.",
      "restore.errFormat": "Некорректная запись HEX в строке {line}.",
      "restore.errChecksum": "Неверная контрольная сумма HEX в строке {line}.",
      "restore.errRecord": "Неподдерживаемая запись HEX в строке {line}.",
      "restore.errAddress": "Неожиданный адрес или длина в строке {line}.",
      "restore.errSize": "Копия не покрывает всю область приложения 100 КиБ.",
      "restore.errEof": "В копии нет завершающей записи HEX.",
      "restore.errTrailing": "Лишние данные после завершающей записи HEX.",
      "restore.errCrc": "CRC в имени файла не совпадает с образом (CRC {crc}).",
      "film.title": "Установка в Windows",
      "hub.setup": "Для приложения x64 нужен WinUSB только на интерфейсе загрузчика 28BD:1227 MI_00. Оставьте обычный HID-драйвер на 28BD:0907.",
      "hub.stop": "Сначала проверьте ревизию. Если код не прочитан или отличается, остановитесь.",
      "page.title": "Star03 Hub — XP-Pen Star 03 V2 / UGEE M708 V2",
      "top.download": "Скачать для платформы",
      "top.language": "Язык",
      "download.soon": "скоро",
      "empty.title": "XP-Pen Star 03 V2",
      "empty.body": "Для Star 03 V2 и UGEE M708 V2 с кодом UG901_BPU1006_V11. В Linux её можно установить прямо из Chromium, в Windows — через приложение.",
      "empty.dfuTitle": "Ожидание загрузчика",
      "empty.dfuBody": "Планшет переключается на 28BD:1227.",
      "unsupported.title.browser": "Браузер не поддерживается",
      "unsupported.title.https": "Нужен HTTPS",
      "unsupported.body.browser": "WebHID и WebUSB недоступны. Откройте страницу в Chrome или Edge.",
      "unsupported.body.https": "WebHID и WebUSB работают только по HTTPS. Откройте защищённый адрес.",
      "connecting.title": "Ожидание устройства…",
      "connecting.body": "Выберите планшет в окне Chrome. Если его нет в списке, закройте OpenTabletDriver или драйвер XP-Pen и переподключите USB.",
      "runtime.title": "Планшет подключён",
      "runtime.body": "Выберите профиль прошивки.",
      "dfu.title": "Обнаружен загрузчик",
      "dfu.body": "Для чтения ревизии нужен обычный режим пера. Если запись прервалась, оставьте USB подключённым и сохраните журнал.",
      "flashing.title": "Идёт обновление",
      "flashing.body": "Не отключайте планшет и не закрывайте вкладку.",
      "done.title": "Прошивка обновлена",
      "done.body": "Планшет подключится автоматически.",
      "error.title": "Ошибка",
      "error.body": "Переподключите планшет и попробуйте снова.",
      "info.device": "Устройство",
      "info.usb": "USB",
      "info.mode": "Прошивка",
      "info.unknown": "Неизвестно",
      "info.dfu": "DFU",
      "success.title": "Прошивка записана",
      "success.body.ready": "Профиль {profile}. CRC {crc} проверен. Планшет в обычном режиме.",
      "success.body.reconnecting": "Профиль {profile}. CRC {crc} проверен. Переподключение…",
      "success.body.restoreReady": "Копия восстановлена. CRC {crc} проверен. Планшет в обычном режиме.",
      "success.body.restoreReconnecting": "Копия восстановлена. CRC {crc} проверен. Переподключение…",
      "success.close": "Закрыть уведомление",
      "info.profile": "Профиль",
      "device.bootloaderName": "Загрузчик XP-Pen",
      "inner.title": "Восстановление",
      "inner.body": "Завершите прерванное обновление через загрузчик.",
      "inner.button": "Продолжить обновление",
      "runtime.enter": "Перейти в загрузчик",
      "runtime.connect": "Уже в загрузчике (DFU)",
      "runtime.hint": "После перехода выберите 28BD:1227 в окне Chrome.",
      "runtime.winNote": "Для входа в режим загрузчика используйте приложение Windows.",
      "runtime.winDownload": "Скачать флешер для Windows",
      "flash.profileLabel": "Профили прошивки",
      "flash.update": "Скачать HEX",
      "install.check": "Проверить планшет",
      "install.confirm": "Стереть и установить",
      "flash.notice": "Закройте драйверы и уберите перо на 5 см. Для D265 работает быстрое копирование. Полное чтение других версий может занять больше часа. Оставьте вкладку открытой и отключите переход в спящий режим.",
      "flash.disconnect": "Отключить",
      "status.ready": "Готово.",
      "status.bootloaderReady": "HID-канал открыт.",
      "status.loading": "Загрузка прошивки…",
      "status.writing": "Запись… {n}/{total}",
      "status.crcOk": "CRC подтверждён. Перезагрузка…",
      "status.success": "Прошивка обновлена.",
      "status.stopped": "Остановлено.",
      "log.connected": "Подключено: {name} ({pid})",
      "log.profile": "Профиль: {key} ({crc})",
      "log.loaded": "Загружено {bytes} байт, {records} записей HEX, {frames} кадров.",
      "log.readStatus": "Чтение состояния загрузчика…",
      "log.bootStatus": "Состояние загрузчика: {value}",
      "log.erase": "Стирание области приложения…",
      "log.eraseOk": "Стирание завершено.",
      "log.programming": "Запись {total} кадров…",
      "log.program": "Кадр {n}/{total}",
      "log.verifyCrc": "Проверка CRC…",
      "log.deviceCrc": "CRC устройства {got}, ожидается {expected}",
      "log.finalize": "FINALIZE отправлен.",
      "log.error": "Ошибка: {message}",
      "warning.title": "Перед прошивкой",
      "warning.bullet1": "Уберите перо на 5+ см от поверхности",
      "warning.bullet2": "Не отключайте USB",
      "warning.cancel": "Отмена",
      "warning.countdown": "Старт через {n} с",
      "toast.flashCanceled": "Прошивка отменена.",
      "connect.device": "Подключить планшет",
      "connect.bootloader": "Подключить загрузчик",
      "connect.again": "Подключить снова",
      "connect.webhidUnavailable": "Подключить устройство",
      "connect.openHttps": "Подключить устройство",
      "tag.recommended": "по умолчанию",
      "tag.speed": "быстрый XY",
      "donate.label": "Поддержать проект",
      "donate.soon": "Донат-ссылка скоро появится",
      "guide.button": "Инструкция",
      "guide.title": "Как подключить",
      "guide.sub": "Chrome или Edge, HTTPS. Закройте OpenTabletDriver или драйвер XP-Pen, если планшета нет в окне выбора.",
      "guide.windows": "Windows",
      "guide.linux": "Linux",
      "guide.win1": "Проверьте ревизию платы. Закройте драйверы и подключите один планшет.",
      "guide.win2": "WinUSB нужен только для 28BD:1227 MI_00 в режиме загрузчика. Оставьте обычные HID-драйверы на месте.",
      "guide.win3": "Уберите перо на 5 см или дальше. Откройте Star03 Hub, выберите профиль и нажмите Check tablet.",
      "guide.win4": "Остановитесь, если проверка не прошла или ID чипа отличается от 0x26A02053.",
      "guide.win5": "Сверьте профиль, нажмите Install firmware и подтвердите запись. До перезапуска не отключайте USB и не приближайте перо.",
      "guide.linux1": "Откройте сайт в Chrome или Chromium. Если планшета нет в списке, выполните команду ниже один раз и переподключите USB.",
      "guide.linux2": "Подключите один планшет, выберите профиль и нажмите «Проверить планшет». Уберите перо минимум на 5 см.",
      "guide.linux3": "Разрешите доступ по USB. При каждом запросе Chrome во время копирования выбирайте TABLET. Перед стиранием сверьте профиль и CRC.",
      "guide.linux4": "Остановите OpenTabletDriver на время прошивки; после — запустите снова.",
      "guide.copy": "Скопировать команду",
      "guide.copied": "Скопировано",
      "guide.copyManual": "Нажмите Ctrl+C, чтобы скопировать",
      "guide.linuxNote": "Правило пишется в /etc/udev/rules.d/70-star03-browser.rules. Если у вас уже есть 70-wacom-browser.rules, эти строки можно добавить туда.",
      "changelog.open": "Что нового",
      "changelog.title": "Что нового",
      "changelog.release": "Открыть релиз",
      "changelog.error": "Не удалось загрузить changelog.",
      "update.available": "доступна",
      "update.whatsNew": "Что нового",
      "update.close": "Скрыть уведомление",
      "repo.source": "Исходники на GitHub",
      "modal.close": "Закрыть",
      "modal.title": "Нативный прошивальщик",
      "modal.sub": "Для систем, где WebUSB не может перевести планшет в DFU.",
      "modal.winMeta": "EXE · x64",
      "modal.browserNote": "<strong>Веб-прошивальщик:</strong> Chrome/Edge и HTTPS. ОС должна разрешать WebUSB для HID-устройств.",
      "modal.manualNote": "<strong>Возврат из копии</strong> · В обычном режиме пера выберите HEX этого планшета и сверьте CRC.",
      "toast.webhidUnavailable": "WebHID недоступен.",
      "toast.usbUnavailable": "Откройте сайт в Chrome или Chromium на Linux либо скачайте приложение для Windows.",
      "toast.windowsDfuUnsupported": "На Windows браузер не может перевести планшет в DFU. Используйте нативный флешер.",
      "toast.noDevice": "Устройство не выбрано.",
      "toast.bootloaderNotSelected": "Загрузчик не выбран.",
      "toast.noBootloader": "Загрузчик не выбран.",
      "toast.noBootloaderDevice": "Загрузчик не выбран.",
      "toast.noTablet": "Планшет не выбран. Нажмите «Подключить устройство» и попробуйте снова.",
      "toast.tabletDisconnected": "Планшет отключён.",
      "toast.disconnected": "Отключено.",
      "toast.manifestError": "Не удалось загрузить манифест прошивки. Откройте сайт по HTTP(S).",
      "toast.insecure": "Ограниченный режим.",
      "toast.bootloaderRequested": "Загрузчик не найден.",
      "toast.updateFailed": "Ошибка обновления.",
      "toast.unexpectedPid": "Неизвестный ID устройства: 0x{pid}.",
      "error.couldNotEnterDfu": "Не удалось войти в DFU: {message}",
      "error.wrongInterface": "У этого HID-интерфейса нет 64-байтного выходного отчёта. Переподключитесь и выберите vendor-интерфейс, а не интерфейс пера или кнопок.",
      "error.webusbOpen": "Нет доступа к USB ({message}). Проверьте разрешения браузера и инструкцию для Linux.",
      "error.crcMismatch": "Несовпадение CRC: ожидается {expected}, получено {got}. Не отключайте планшет, повторите обновление.",
      "error.transactionPending": "Предыдущий HID-запрос ещё выполняется.",
      "error.timeout": "Команда {cmd} не ответила.",
      "error.firmwareLoad": "Не удалось загрузить {file}: HTTP {status}.",
      "error.firmwareEmpty": "Файл прошивки пуст.",
      "error.firmwareTruncated": "Файл прошивки обрезан.",
    },
    zh: {
      "hub.revision": "哪些设备兼容？",
      "check.usb": "读取 USB 固件编号",
      "check.match": "固件编号一致。安装时 Hub 会检查芯片。",
      "check.win": "下载硬件版本检测工具 · Windows x64",
      "hub.check": "Star 03 V2 和 UGEE M708 V2 可能使用相同的 USB ID。请在正常模式下读取固件编号。Windows 用户可运行 Star03 Check 并按 Ctrl+C 复制报告。写入前 Hub 会检查芯片。两个编号都必须一致。",
      "hub.driver": "更新前关闭驱动程序，设备重新连接后再启动。保留工作区域和旋转设置，测试原始输入时关闭滤波器。",
      "linux.web": "浏览器",
      "hub.win": "下载 Windows 版",
      "film.watch": "观看安装视频",
      "film.body": "选择配置，核对硬件版本，并在安装前备份当前固件。",
      "backup.list": "此浏览器中的固件备份",
      "backup.reading": "正在备份当前固件 · {n}% · 重启时请勿断开 USB。",
      "backup.saved": "HEX 已存入此浏览器。请另存到本地。",
      "backup.hub": "已安装 Hub 固件，设备上没有原厂固件。",
      "backup.error": "备份失败，未擦除固件。",
      "restore.pick": "选择 HEX 备份…",
      "restore.item": "恢复",
      "restore.backup": "已保存的 HEX 备份",
      "restore.note": "仅使用此设备的备份。请以正常模式连接，恢复前检查硬件版本。",
      "restore.run": "恢复备份",
      "restore.confirm": "擦除并恢复备份",
      "restore.log": "备份镜像：{name}（{crc}）",
      "restore.validated": "备份校验通过。CRC {crc}。",
      "restore.connect": "请先以正常模式连接设备。",
      "restore.errEmpty": "备份文件为空。",
      "restore.errBig": "备份文件过大。",
      "restore.errFormat": "第 {line} 行 HEX 记录无效。",
      "restore.errChecksum": "第 {line} 行 HEX 校验和错误。",
      "restore.errRecord": "第 {line} 行 HEX 记录类型不受支持。",
      "restore.errAddress": "第 {line} 行地址或长度不正确。",
      "restore.errSize": "备份未覆盖完整的 100 KiB 应用程序区域。",
      "restore.errEof": "备份缺少 HEX 结束记录。",
      "restore.errTrailing": "HEX 结束记录后存在多余数据。",
      "restore.errCrc": "文件名中的 CRC 与镜像不匹配（CRC {crc}）。",
      "film.title": "在 Windows 上安装",
      "hub.setup": "仅需为引导接口 28BD:1227 MI_00 安装 WinUSB。请保留 28BD:0907 的 HID 驱动。",
      "hub.stop": "请先检查硬件版本。无法读取或编号不符时请停止。",
      "page.title": "Star03 Hub — XP-Pen Star 03 V2 / UGEE M708 V2",
      "top.download": "选择下载平台",
      "top.language": "语言",
      "download.soon": "即将推出",
      "empty.title": "XP-Pen Star 03 V2",
      "empty.body": "适用于固件编号为 UG901_BPU1006_V11 的 Star 03 V2 和 UGEE M708 V2。Linux 可直接使用 Chromium 刷写，Windows 请使用桌面应用。",
      "empty.dfuTitle": "正在等待引导程序",
      "empty.dfuBody": "平板正在切换到 28BD:1227。",
      "unsupported.title.browser": "浏览器不受支持",
      "unsupported.title.https": "需要 HTTPS",
      "unsupported.body.browser": "WebHID 和 WebUSB 不可用。请使用 Chrome 或 Edge 打开页面。",
      "unsupported.body.https": "WebHID 和 WebUSB 仅在 HTTPS 下可用。请打开安全地址。",
      "connecting.title": "正在等待设备…",
      "connecting.body": "请在 Chrome 弹窗中选择平板。如果列表中没有，请关闭 OpenTabletDriver 或 XP-Pen 驱动，然后重新连接 USB。",
      "runtime.title": "数位板已连接",
      "runtime.body": "选择固件配置。",
      "dfu.title": "已检测到引导模式",
      "dfu.body": "请在正常模式下开始以读取固件编号。如写入中断，请保持 USB 连接并保存日志。",
      "flashing.title": "正在更新",
      "flashing.body": "请勿断开平板或关闭此标签页。",
      "done.title": "更新完成",
      "done.body": "平板将自动重新连接。",
      "error.title": "错误",
      "error.body": "请重新连接平板后重试。",
      "info.device": "设备",
      "info.usb": "USB",
      "info.mode": "固件",
      "info.unknown": "未知",
      "info.dfu": "DFU",
      "success.title": "固件已写入",
      "success.body.ready": "配置文件 {profile}。CRC {crc} 校验通过。平板已回到正常模式。",
      "success.body.reconnecting": "配置文件 {profile}。CRC {crc} 校验通过。正在重新连接…",
      "success.body.restoreReady": "备份已恢复。CRC {crc} 校验通过。平板已回到正常模式。",
      "success.body.restoreReconnecting": "备份已恢复。CRC {crc} 校验通过。正在重新连接…",
      "success.close": "关闭通知",
      "info.profile": "配置文件",
      "device.bootloaderName": "XP-Pen 引导程序",
      "inner.title": "恢复",
      "inner.body": "通过引导程序完成中断的更新。",
      "inner.button": "继续更新",
      "runtime.enter": "进入引导模式",
      "runtime.connect": "已在 DFU 模式",
      "runtime.hint": "切换后，请在 Chrome 中选择 28BD:1227。",
      "runtime.winNote": "请使用 Windows 应用进入引导模式。",
      "runtime.winDownload": "下载 Windows 刷写器",
      "flash.profileLabel": "固件配置",
      "flash.update": "下载 HEX",
      "install.check": "检查设备",
      "install.confirm": "擦除并安装",
      "flash.notice": "关闭驱动，将笔移开至少 5 厘米。D265 支持快速备份。其他版本的完整备份可能超过一小时。保持此页打开，避免电脑休眠。",
      "flash.disconnect": "断开连接",
      "status.ready": "就绪。",
      "status.bootloaderReady": "HID 通道已打开。",
      "status.loading": "正在加载固件…",
      "status.writing": "正在写入… {n}/{total}",
      "status.crcOk": "CRC 校验通过。正在重启…",
      "status.success": "固件已更新。",
      "status.stopped": "已停止。",
      "log.connected": "已连接：{name}（{pid}）",
      "log.profile": "配置文件：{key}（{crc}）",
      "log.loaded": "已加载 {bytes} 字节、{records} 条 HEX 记录、{frames} 帧。",
      "log.readStatus": "正在读取引导程序状态…",
      "log.bootStatus": "引导程序状态：{value}",
      "log.erase": "正在擦除应用程序区域…",
      "log.eraseOk": "擦除完成。",
      "log.programming": "正在写入 {total} 帧…",
      "log.program": "帧 {n}/{total}",
      "log.verifyCrc": "正在校验 CRC…",
      "log.deviceCrc": "设备 CRC {got}，预期 {expected}",
      "log.finalize": "FINALIZE 已发送。",
      "log.error": "错误：{message}",
      "warning.title": "刷写前",
      "warning.bullet1": "请将笔移开 5 厘米以上",
      "warning.bullet2": "请勿断开 USB",
      "warning.cancel": "取消",
      "warning.countdown": "{n} 秒后开始",
      "toast.flashCanceled": "已取消刷写。",
      "connect.device": "连接数位板",
      "connect.bootloader": "连接引导程序",
      "connect.again": "重新连接",
      "connect.webhidUnavailable": "连接设备",
      "connect.openHttps": "连接设备",
      "tag.recommended": "默认",
      "tag.speed": "快速 XY",
      "donate.label": "支持项目",
      "donate.soon": "捐赠链接即将推出",
      "guide.button": "安装指南",
      "guide.title": "连接指南",
      "guide.sub": "需要 Chrome/Edge 和 HTTPS。如果浏览器找不到平板，请关闭 OpenTabletDriver 或 XP-Pen 驱动。",
      "guide.windows": "Windows",
      "guide.linux": "Linux",
      "guide.win1": "确认电路板版本，关闭数位板驱动，仅连接一台设备。",
      "guide.win2": "仅在引导模式下为 28BD:1227 MI_00 使用 WinUSB。保留正常模式的 HID 驱动。",
      "guide.win3": "将笔移开至少 5 厘米。打开 Star03 Hub，选择配置并点击 Check tablet。",
      "guide.win4": "若验证失败或芯片 ID 不是 0x26A02053，请停止。",
      "guide.win5": "确认配置，点击 Install firmware 并确认。重启前不要拔出 USB 或靠近笔。",
      "guide.linux1": "使用 Chrome 或 Chromium。若找不到设备，运行下方命令后重新连接 USB。",
      "guide.linux2": "连接一台设备，选择配置并点击检查设备。请将笔移开至少 5 厘米。",
      "guide.linux3": "允许 USB 访问。备份过程中每次 Chrome 提示时重新选择 TABLET。擦除前确认配置与 CRC。",
      "guide.linux4": "刷写时请停止 OpenTabletDriver，完成后再启动。",
      "guide.copy": "复制命令",
      "guide.copied": "已复制",
      "guide.copyManual": "按 Ctrl+C 复制",
      "guide.linuxNote": "规则写入 /etc/udev/rules.d/70-star03-browser.rules。如果已有 70-wacom-browser.rules，可以把这些行追加进去。",
      "changelog.open": "更新内容",
      "changelog.title": "更新内容",
      "changelog.release": "打开版本发布",
      "changelog.error": "无法加载更新日志。",
      "update.available": "已可用",
      "update.whatsNew": "更新内容",
      "update.close": "关闭更新提示",
      "repo.source": "GitHub 源码",
      "modal.close": "关闭",
      "modal.title": "原生刷写器",
      "modal.sub": "适用于 WebUSB 无法将平板切换到 DFU 的系统。",
      "modal.winMeta": "EXE · x64",
      "modal.browserNote": "<strong>网页刷写器：</strong>需要 Chrome/Edge 和 HTTPS。系统必须允许 WebUSB 访问 HID 设备。",
      "modal.manualNote": "<strong>恢复备份</strong> · 正常模式下选择此设备的 HEX 文件，核对 CRC。",
      "toast.webhidUnavailable": "WebHID 不可用。",
      "toast.usbUnavailable": "请在 Linux 使用 Chrome 或 Chromium，或下载 Windows 应用。",
      "toast.windowsDfuUnsupported": "在 Windows 上浏览器无法将平板切换到 DFU。请使用原生刷写器。",
      "toast.noDevice": "未选择设备。",
      "toast.bootloaderNotSelected": "未选择引导程序。",
      "toast.noBootloader": "未选择引导程序。",
      "toast.noBootloaderDevice": "未选择引导程序。",
      "toast.noTablet": "未选择平板。请点击“连接设备”重试。",
      "toast.tabletDisconnected": "平板已断开。",
      "toast.disconnected": "已断开连接。",
      "toast.manifestError": "固件清单加载失败。请通过 HTTP(S) 打开网站。",
      "toast.insecure": "受限模式。",
      "toast.bootloaderRequested": "未找到引导程序。",
      "toast.updateFailed": "更新失败。",
      "toast.unexpectedPid": "意外的产品 ID：0x{pid}。",
      "error.couldNotEnterDfu": "无法进入 DFU：{message}",
      "error.wrongInterface": "此 HID 接口没有 64 字节输出报告。请重新连接并选择 vendor 接口，而不是笔或快捷键接口。",
      "error.webusbOpen": "无法打开 USB ({message})。请检查浏览器权限和 Linux 设置。",
      "error.crcMismatch": "CRC 不匹配：预期 {expected}，实际 {got}。请勿断开平板并重试更新。",
      "error.transactionPending": "上一个 HID 请求仍在执行。",
      "error.timeout": "命令 {cmd} 超时。",
      "error.firmwareLoad": "无法加载 {file}：HTTP {status}。",
      "error.firmwareEmpty": "固件文件为空。",
      "error.firmwareTruncated": "固件文件不完整。",
    }
  };

  function detectLang() {
    let saved = null;
    try {
      saved = localStorage.getItem("star03-lang");
    } catch (_) {}
    if (saved && TRANSLATIONS[saved]) return saved;
    const nav = (typeof navigator !== "undefined" && navigator.language ? navigator.language : "en").toLowerCase();
    if (nav.startsWith("ru")) return "ru";
    if (nav.startsWith("zh")) return "zh";
    return "en";
  }

  let lang = detectLang();

  function t(key, vars) {
    const dict = TRANSLATIONS[lang] || TRANSLATIONS.en;
    let value = dict[key] ?? TRANSLATIONS.en[key] ?? key;
    if (vars) {
      for (const [name, replacement] of Object.entries(vars)) {
        value = value.replaceAll(`{${name}}`, String(replacement));
      }
    }
    return value;
  }

  const PROFILE_NAMES = {
  "g6n4": [
    "4 XY samples · raw",
    "4 замера XY без сглаживания",
    "4 次 XY 采样，无平滑"
  ],
  "g6speed": [
    "Fast XY · raw + pressure",
    "Быстрый XY с нажимом",
    "快速 XY 和压感"
  ],
};
  const FALLBACK_PROFILES = [
    {"key": "g6n4", "file": "g6n4.b64", "crc": 19372, "crc_hex": "0x4BAC"},
    {"key": "g6speed", "file": "g6speed.b64", "crc": 58534, "crc_hex": "0xE4A6"},
  ];

  const $ = (sel, root = document) => root.querySelector(sel);
  const $$ = (sel, root = document) => Array.from(root.querySelectorAll(sel));

  const ui = {
    card: $("#deviceCard"),
    title: $("#cardTitle"),
    text: $("#cardText"),
    inner: $("#innerCard"),
    info: $("#deviceInfo"),
    infoName: $("#infoName"),
    infoUsb: $("#infoUsb"),
    infoMode: $("#infoMode"),
    infoProfile: $("#infoProfile"),
    runtime: $("#runtimePanel"),
    flashPanel: $("#flashPanel"),
    profileGrid: $("#profileGrid"),
    flashBtn: $("#flashBtn"),
    disconnectBtn: $("#disconnectBtn"),
    progress: $("#progressBar"),
    flashStatus: $("#flashStatus"),
    flashLog: $("#flashLog"),
    flashWarning: $("#flashWarning"),
    flashWarningCount: $("#flashWarningCount"),
    flashWarningBar: $("#flashWarningBar"),
    flashWarningCancel: $("#flashWarningCancel"),
    connectBtn: $("#connectBtn"),
    enterDfuBtn: $("#enterDfuBtn"),
    connectDfuBtn: $("#connectDfuBtn"),
    runtimeHint: $("#runtimeHint"),
    runtimeWindows: $("#runtimeWindows"),
    dfuBtn: $("#dfuBtn"),
    linuxBrowser: $("#linuxBrowser"),
    nativeModal: $("#nativeModal"),
    modalClose: $("#modalClose"),
    guideBtn: $("#guideBtn"),
    guideModal: $("#guideModal"),
    guideClose: $("#guideClose"),
    guideCopy: $("#guideCopy"),
    guideUdev: $("#guideUdev"),
    guideTabs: $$("[data-guide-tab]"),
    guidePanels: $$("[data-guide-panel]"),
    versionLabel: $("#versionLabel"),
    changelogBtn: $("#changelogBtn"),
    changelogModal: $("#changelogModal"),
    changelogClose: $("#changelogClose"),
    changelogVersion: $("#changelogVersion"),
    changelogDate: $("#changelogDate"),
    changelogList: $("#changelogList"),
    changelogLink: $("#changelogLink"),
    repoLink: $("#repoLink"),
    updateBanner: $("#updateBanner"),
    updateVersion: $("#updateVersion"),
    updateDetails: $("#updateDetails"),
    updateClose: $("#updateClose"),
    langBtn: $("#langBtn"),
    langMenu: $("#langMenu"),
    downloadBtn: $("#downloadBtn"),
    downloadMenu: $("#downloadMenu"),
    langCode: $("#langCode"),
    langOptions: $$(".lang-option"),
    successBanner: $("#successBanner"),
    successTitle: $("#successTitle"),
    successText: $("#successText"),
    successClose: $("#successClose"),
    restoreActions: $("#restoreActions"),
    restorePick: $("#restorePick"),
    restoreFile: $("#restoreFile"),
    restoreBox: $("#restoreBox"),
    restoreName: $("#restoreName"),
    restoreCrc: $("#restoreCrc"),
    restoreBtn: $("#restoreBtn"),
    restoreClear: $("#restoreClear"),
    toast: $("#toast"),
  };

  const state = {
    mode: "empty", // empty | connecting | runtime | dfu | flashing | done | error
    device: null,
    transport: null,
    profiles: FALLBACK_PROFILES,
    selected: "g6n4",
    busy: false,
    lastError: "",
    expectDisconnect: false,
    awaitingDfu: false,
    userDisconnected: false,
    fwCache: new Map(),
    firmwareLabel: null,
    successInfo: null,
    restore: null,
    successLeaving: false,
    versionInfo: null,
    updateDismissed: false,
    lastUpdateVersion: "",
  };

  const hidSupported = typeof navigator !== "undefined" && "hid" in navigator;
  const usbSupported = typeof navigator !== "undefined" && "usb" in navigator;

  // ---------------------------------------------------------------------------
  // UI helpers
  // ---------------------------------------------------------------------------

  function sleep(ms) {
    return new Promise((resolve) => setTimeout(resolve, ms));
  }

  function hex(bytes, max = 24) {
    const arr = Array.from(bytes.slice(0, max));
    return arr.map((b) => b.toString(16).padStart(2, "0")).join(" ") + (bytes.length > max ? " …" : "");
  }

  function toast(message, isError = false) {
    if (!ui.toast) return;
    ui.toast.textContent = message;
    ui.toast.classList.toggle("err", isError);
    ui.toast.classList.add("show");
    clearTimeout(toast._timer);
    toast._timer = setTimeout(() => ui.toast.classList.remove("show"), isError ? 6000 : 3500);
  }

  function logLine(text) {
    if (!ui.flashLog) return;
    const time = new Date().toLocaleTimeString([], { hour12: false });
    ui.flashLog.textContent += `[${time}] ${text}\n`;
    ui.flashLog.scrollTop = ui.flashLog.scrollHeight;
  }

  function setProgress(percent) {
    if (!ui.progress) return;
    const value = Math.max(0, Math.min(100, percent)) / 100;
    ui.progress.style.transform = `scaleX(${value})`;
  }

  function setFlashStatus(text, cls = "") {
    if (!ui.flashStatus) return;
    ui.flashStatus.textContent = text;
    ui.flashStatus.classList.remove("ok", "err");
    if (cls) ui.flashStatus.classList.add(cls);
  }

  function selectedProfile() {
    return state.profiles.find((p) => p.key === state.selected) || state.profiles[0];
  }

  function setMode(mode, error = "") {
    state.mode = mode;
    if (error) state.lastError = error;
    render();
  }

  function profileDisplay(profile) {
    const index = { en: 0, ru: 1, zh: 2 }[lang] ?? 0;
    return { key: profile.key, name: PROFILE_NAMES[profile.key][index] };
  }

  function renderProfiles() {
    if (!ui.profileGrid) return;
    ui.profileGrid.innerHTML = "";
    $("#hexKey").textContent = state.selected;
    for (const p of state.profiles) {
      const parts = profileDisplay(p);
      const btn = document.createElement("button");
      btn.type = "button";
      btn.className = "profile-card" + (p.key === state.selected ? " selected" : "");
      btn.dataset.key = p.key;
      btn.disabled = state.busy || state.mode === "flashing";
      btn.setAttribute("aria-pressed", p.key === state.selected ? "true" : "false");
      btn.innerHTML = `
        <span class="selector" aria-hidden="true"></span>
          <span class="profile-key">${parts.key}</span>
          <span class="profile-title">${parts.name}</span>
          ${p.key === "g6n4" ? `<span class="tag tag-mint">${t("tag.recommended")}</span>` : p.key === "g6speed" ? `<span class="tag tag-amber">${t("tag.speed")}</span>` : ""}
        <span class="profile-meta">CRC ${p.crc_hex || "n/a"}</span>
      `;
      btn.addEventListener("click", () => {
        if (state.busy || state.mode === "flashing") return;
        state.selected = p.key;
        render();
      });
      ui.profileGrid.appendChild(btn);
    }
  }

  function setInfo() {
    const dev = state.device;
    if (!dev) {
      if (ui.infoName) ui.infoName.textContent = "n/a";
      if (ui.infoUsb) ui.infoUsb.textContent = "n/a";
      if (ui.infoMode) ui.infoMode.textContent = "n/a";
      if (ui.infoProfile) ui.infoProfile.textContent = "n/a";
      return;
    }
    const vid = dev.vendorId.toString(16).padStart(4, "0").toUpperCase();
    const pid = dev.productId.toString(16).padStart(4, "0").toUpperCase();
    if (ui.infoName) ui.infoName.textContent = dev.productName || "Star 03 V2 / M708 V2";
    if (ui.infoUsb) ui.infoUsb.textContent = `${vid}:${pid}`;
    if (ui.infoMode) {
      if (dev.productId === DFU_PID) ui.infoMode.textContent = t("info.dfu");
      else if (dev.productId === RUNTIME_PID) ui.infoMode.textContent = state.firmwareLabel || t("info.unknown");
      else ui.infoMode.textContent = "n/a";
    }
    const active = selectedProfile();
    if (ui.infoProfile) {
      ui.infoProfile.textContent = state.restore ? t("restore.backup") + " · " + state.restore.crcHex : active ? active.key + " · " + profileDisplay(active).name : "n/a";
    }
  }

  let successHideTimer = null;

  function clearSuccessHide() {
    if (!successHideTimer) return;
    clearTimeout(successHideTimer);
    successHideTimer = null;
  }

  function scheduleSuccessHide(ms) {
    clearSuccessHide();
    successHideTimer = setTimeout(dismissSuccess, ms);
  }

  function resetSuccess() {
    clearSuccessHide();
    state.successInfo = null;
    state.successLeaving = false;
    if (ui.successBanner) {
      ui.successBanner.hidden = true;
      ui.successBanner.classList.remove("is-leaving");
    }
  }

  function finishSuccessDismiss() {
    if (!state.successLeaving) return;
    state.successLeaving = false;
    state.successInfo = null;
    if (ui.successBanner) {
      ui.successBanner.hidden = true;
      ui.successBanner.classList.remove("is-leaving");
    }
  }

  function dismissSuccess() {
    if (!state.successInfo || state.successLeaving) return;
    clearSuccessHide();
    state.successLeaving = true;
    if (!ui.successBanner || ui.successBanner.hidden) {
      finishSuccessDismiss();
      return;
    }
    ui.successBanner.classList.add("is-leaving");
    setTimeout(finishSuccessDismiss, 320);
  }

  function renderSuccess() {
    if (!ui.successBanner || state.successLeaving) return;
    const info = state.successInfo;
    if (!info) {
      ui.successBanner.hidden = true;
      return;
    }
    ui.successBanner.hidden = false;
    ui.successBanner.classList.remove("is-leaving");
    if (ui.successTitle) ui.successTitle.textContent = t("success.title");
    if (ui.successText) {
      const key = info.restore
        ? (info.ready ? "success.body.restoreReady" : "success.body.restoreReconnecting")
        : (info.ready ? "success.body.ready" : "success.body.reconnecting");
      ui.successText.textContent = t(key, { profile: info.profile, crc: info.crc });
    }
    if (ui.successClose) ui.successClose.setAttribute("aria-label", t("success.close"));
  }

  function render() {
    if (!ui.card) return;
    ui.card.dataset.mode = state.mode;
    const connected = ["runtime", "dfu", "flashing"].includes(state.mode);
    const browserReady = linuxFlash && window.isSecureContext;
    const winStart = $("#winStart");
    winStart.hidden = connected || state.busy;
    winStart.classList.toggle("btn-primary", !browserReady);
    $("#devicePanel").hidden = !state.device || !connected;
    $("#linuxNotice").hidden = !browserReady || state.mode !== "runtime";
    installBtn.hidden = !!state.restore || !browserReady || state.mode !== "runtime" || state.busy;
    ui.flashBtn.hidden = !!state.restore || state.busy;
    $("#profileGrid").hidden = !!state.restore;
    $("#flashPanelTitle").textContent = t(state.restore ? "restore.run" : "flash.profileLabel");
    const showFlash = true;
    if (ui.inner) ui.inner.hidden = true;
    if (ui.info) ui.info.hidden = false;
    if (ui.runtime) ui.runtime.hidden = true;
    if (ui.enterDfuBtn) ui.enterDfuBtn.hidden = true;
    if (ui.runtimeHint) ui.runtimeHint.hidden = IS_WINDOWS;
    if (ui.runtimeWindows) ui.runtimeWindows.hidden = !IS_WINDOWS;
    if (ui.flashPanel) ui.flashPanel.hidden = !showFlash;
    if (ui.connectBtn) {
      ui.connectBtn.hidden = connected || !browserReady || state.busy;
      ui.connectBtn.disabled = state.busy || !browserReady;
      const label = !hidSupported
        ? t(window.isSecureContext ? "connect.webhidUnavailable" : "connect.openHttps")
        : state.awaitingDfu
          ? t("connect.bootloader")
          : state.mode === "done"
            ? t("connect.again")
            : t("connect.device");
      ui.connectBtn.innerHTML = `<svg viewBox="0 0 24 24" width="14" height="14" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true" focusable="false"><path d="M9 7V3m6 4V3M8 7h8v3a4 4 0 0 1-4 4 4 4 0 0 1-4-4V7Zm4 11v3"/></svg> ${label}`;
    }
    $("#revisionCheck").disabled = state.busy;
    if (ui.restoreActions) ui.restoreActions.hidden = !browserReady;
    if (ui.restorePick) ui.restorePick.disabled = state.busy || state.mode === "flashing";
    if (ui.restoreBox) ui.restoreBox.hidden = !state.restore;
    if (ui.restoreName) ui.restoreName.textContent = state.restore ? state.restore.name : "";
    if (ui.restoreCrc) ui.restoreCrc.textContent = state.restore ? `CRC ${state.restore.crcHex}` : "";
    if (ui.restoreBtn) {
      ui.restoreBtn.hidden = state.mode !== "runtime" || state.busy;
      ui.restoreBtn.disabled = state.busy || state.mode !== "runtime";
    }
    if (ui.restoreClear) ui.restoreClear.disabled = state.busy;
    if (ui.flashBtn) ui.flashBtn.disabled = state.busy;
    if (ui.disconnectBtn) ui.disconnectBtn.hidden = !connected || state.busy;
    if (ui.disconnectBtn) ui.disconnectBtn.disabled = state.busy || state.mode === "flashing";
    if (ui.enterDfuBtn) ui.enterDfuBtn.disabled = state.busy;
    if (ui.connectDfuBtn) ui.connectDfuBtn.disabled = state.busy;
    if (ui.dfuBtn) ui.dfuBtn.disabled = state.busy || !browserReady;
    renderProfiles();
    setInfo();

    switch (state.mode) {
      case "empty":
        if (!IS_WINDOWS && /Linux/.test(navigator.platform) && !/Android/.test(navigator.userAgent) && !browserReady) {
          ui.title.textContent = t(window.isSecureContext ? "unsupported.title.browser" : "unsupported.title.https");
          ui.text.textContent = t(window.isSecureContext ? "unsupported.body.browser" : "unsupported.body.https");
          break;
        }
        ui.title.textContent = t(state.awaitingDfu ? "empty.dfuTitle" : "empty.title");
        ui.text.textContent = t(state.awaitingDfu ? "empty.dfuBody" : "empty.body");
        break;
      case "connecting":
        ui.title.textContent = t("connecting.title");
        ui.text.textContent = t("connecting.body");
        break;
      case "runtime":
        ui.title.textContent = t("runtime.title");
        ui.text.textContent = t(state.restore ? "restore.note" : "runtime.body");
        break;
      case "dfu":
        ui.title.textContent = t("dfu.title");
        ui.text.textContent = t("dfu.body");
        break;
      case "flashing":
        ui.title.textContent = t("flashing.title");
        ui.text.textContent = t("flashing.body");
        break;
      case "done":
        ui.title.textContent = t("done.title");
        ui.text.textContent = t("done.body");
        break;
      case "error":
        ui.title.textContent = t("error.title");
        ui.text.textContent = state.lastError || t("error.body");
        break;
    }
    renderSuccess();
    renderChangelog();
  }

  function applyLanguage() {
    document.documentElement.lang = lang;
    document.title = t("page.title");
    for (const el of $$("[data-i18n]")) el.textContent = t(el.dataset.i18n);
    for (const el of $$("[data-i18n-html]")) el.innerHTML = t(el.dataset.i18nHtml);
    for (const el of $$("[data-i18n-aria-label]")) el.setAttribute("aria-label", t(el.dataset.i18nAriaLabel));
    for (const el of $$("[data-i18n-title]")) el.title = t(el.dataset.i18nTitle);
    if (ui.langBtn) ui.langBtn.setAttribute("aria-label", t("top.language"));
    if (ui.langCode) ui.langCode.textContent = lang === "zh" ? "中文" : lang === "ru" ? "Рус" : "Eng";
    for (const option of ui.langOptions) {
      const active = option.dataset.lang === lang;
      option.classList.toggle("active", active);
      option.setAttribute("aria-checked", active ? "true" : "false");
    }
    render();
    if (state.mode === "dfu" && state.transport) setFlashStatus(t("status.bootloaderReady"));
    else if (state.mode === "done") setFlashStatus(t("status.success"), "ok");
    else if (state.mode === "error") setFlashStatus(t("status.stopped"), "err");
    else if (state.mode === "empty" || state.mode === "runtime") setFlashStatus(t("status.ready"));
  }

  function openLangMenu() {
    if (!ui.langMenu || !ui.langBtn) return;
    closeDownloadMenu();
    ui.langMenu.hidden = false;
    ui.langBtn.setAttribute("aria-expanded", "true");
  }

  function closeLangMenu() {
    if (!ui.langMenu || !ui.langBtn) return;
    ui.langMenu.hidden = true;
    ui.langBtn.setAttribute("aria-expanded", "false");
  }

  function openDownloadMenu() {
    if (!ui.downloadMenu || !ui.downloadBtn) return;
    closeLangMenu();
    ui.downloadMenu.hidden = false;
    ui.downloadBtn.setAttribute("aria-expanded", "true");
  }

  function closeDownloadMenu() {
    if (!ui.downloadMenu || !ui.downloadBtn) return;
    ui.downloadMenu.hidden = true;
    ui.downloadBtn.setAttribute("aria-expanded", "false");
  }

  function setLanguage(next) {
    if (!TRANSLATIONS[next] || next === lang) {
      closeLangMenu();
      return;
    }
    lang = next;
    try {
      localStorage.setItem("star03-lang", lang);
    } catch (_) {}
    closeLangMenu();
    applyLanguage();
  }

  // ---------------------------------------------------------------------------
  // DFU frame codec
  // ---------------------------------------------------------------------------

  function crc16(data) {
    let crc = 0;
    for (let i = 0; i < data.length; i++) {
      crc ^= data[i] << 8;
      for (let bit = 0; bit < 8; bit++) {
        crc = crc & 0x8000 ? ((crc << 1) ^ 0x1021) & 0xffff : (crc << 1) & 0xffff;
      }
    }
    return crc & 0xffff;
  }

  function encodeFrame(body) {
    const crc = crc16(body);
    const withCrc = new Uint8Array(body.length + 2);
    withCrc.set(body, 0);
    withCrc[body.length] = crc & 0xff;
    withCrc[body.length + 1] = (crc >> 8) & 0xff;
    const out = [0x01];
    for (const b of withCrc) {
      if (b === 0x01 || b === 0x04 || b === 0x10) out.push(0x10);
      out.push(b);
    }
    out.push(0x04);
    return new Uint8Array(out);
  }

  class FrameDecoder {
    constructor() {
      this.reset();
    }
    reset() {
      this.inFrame = false;
      this.escaped = false;
      this.out = [];
    }
    feed(data) {
      const frames = [];
      for (let i = 0; i < data.length; i++) {
        const b = data[i];
        if (!this.inFrame) {
          if (b === 0x01) {
            this.inFrame = true;
            this.escaped = false;
            this.out = [];
          }
          continue;
        }
        if (this.escaped) {
          this.out.push(b);
          this.escaped = false;
          continue;
        }
        if (b === 0x10) {
          this.escaped = true;
          continue;
        }
        if (b === 0x04) {
          this.inFrame = false;
          if (this.out.length >= 2) {
            const body = new Uint8Array(this.out.slice(0, -2));
            const got = this.out[this.out.length - 2] | (this.out[this.out.length - 1] << 8);
            const calc = crc16(body);
            if (got === calc) frames.push(body);
            else console.warn("Star03: bad frame CRC", got.toString(16), calc.toString(16));
          }
          continue;
        }
        this.out.push(b);
      }
      return frames;
    }
  }

  // ---------------------------------------------------------------------------
  // WebHID transport
  // ---------------------------------------------------------------------------

  class HidTransport {
    constructor(device) {
      this.device = device;
      this.decoder = new FrameDecoder();
      this.pending = null;
      this.onReport = this.onReport.bind(this);
      this.closed = false;
    }
    async open() {
      if (!this.device.opened) await this.device.open();
      this.device.addEventListener("inputreport", this.onReport);
    }
    onReport(event) {
      const view = event.data;
      const data = new Uint8Array(view.buffer, view.byteOffset, view.byteLength);
      const frames = this.decoder.feed(data);
      for (const body of frames) this.onFrame(body);
    }
    onFrame(body) {
      if (!body.length) return;
      const cmd = body[0];
      const payload = body.slice(1);
      if (this.pending && this.pending.cmd === cmd) {
        const p = this.pending;
        p.resolve(payload);
        return;
      }
      logLine(`RX cmd ${cmd}: ${hex(payload)}`);
    }
    async sendFrame(frame) {
      if (frame.length > REPORT_SIZE) throw new Error("DFU frame exceeds one HID report");
      const report = new Uint8Array(REPORT_SIZE);
      report.set(frame);
      await this.device.sendReport(0, report);
    }
    transact(cmd, payload, timeout = 6000) {
      if (this.pending) return Promise.reject(new Error(t("error.transactionPending")));
      const frame = encodeFrame(Uint8Array.of(cmd, ...payload));
      return new Promise((resolve, reject) => {
        // An input event may precede completion of the corresponding WebHID write.
        let sent = false, reply;
        const finish = () => {
          if (sent && reply && this.pending === request) {
            clearTimeout(request.timer);
            this.pending = null;
            resolve(reply);
          }
        };
        const fail = err => {
          if (this.pending !== request) return;
          clearTimeout(request.timer);
          this.pending = null;
          reject(err);
        };
        const request = {
          cmd, resolve: data => { reply = data; finish(); },
          timer: setTimeout(() => fail(new Error(t("error.timeout", { cmd }))), timeout)
        };
        this.pending = request;
        this.sendFrame(frame).then(() => { sent = true; finish(); }, fail);
      });
    }
    async finalize() {
      const frame = encodeFrame(new Uint8Array([0x05]));
      try {
        await this.sendFrame(frame);
      } catch (_) {
        // The device may reboot before the last report completes.
      }
    }
    async close() {
      if (this.closed) return;
      this.closed = true;
      try {
        this.device.removeEventListener("inputreport", this.onReport);
      } catch (_) {}
      try {
        await this.device.close();
      } catch (_) {}
    }
  }

  // ---------------------------------------------------------------------------
  // Firmware loading
  // ---------------------------------------------------------------------------

  async function loadFirmware(profile) {
    if (state.fwCache.has(profile.key)) return state.fwCache.get(profile.key);
    const res = await fetch(`firmware/${profile.file}`);
    if (!res.ok) throw new Error(t("error.firmwareLoad", { file: profile.file, status: res.status }));
    const b64 = (await res.text()).trim();
    const bin = atob(b64);
    const bytes = new Uint8Array(bin.length);
    for (let i = 0; i < bin.length; i++) bytes[i] = bin.charCodeAt(i);
    if (bytes.length < 1024) throw new Error(t("error.firmwareEmpty"));
    state.fwCache.set(profile.key, bytes);
    return bytes;
  }

  function splitRecords(stream) {
    const records = [];
    let pos = 0;
    while (pos < stream.length) {
      if (pos + 5 > stream.length) throw new Error(t("error.firmwareTruncated"));
      const len = stream[pos];
      const total = 5 + len;
      if (pos + total > stream.length) throw new Error(t("error.firmwareTruncated"));
      records.push(stream.subarray(pos, pos + total));
      pos += total;
    }
    return records;
  }

  // Validate every Intel HEX record before any erase request.
  function validateImage(records, profile) {
    const image = new Uint8Array(APP_SIZE);
    let high = -1, written = 0, eof = false;
    const bad = () => { throw new Error(t("error.firmwareTruncated")); };
    for (const r of records) {
      const address = r[1] * 256 + r[2];
      if (eof || (r.reduce((a,b) => a+b, 0) & 255)) bad();
      if (r[3] === 4 && !address && r[0] === 2) {
        high = (r[4] * 256 + r[5]) * 65536;
      } else if (r[3] === 0 && high + address === APP_BASE - 0x80000000 + written &&
                 r[0] === 16 && written + 16 <= APP_SIZE) {
        image.set(r.subarray(4,20),written);
        written += 16;
      } else if (r[3] === 1 && !address && !r[0]) eof = true;
      else bad();
    }
    if (!eof || written !== APP_SIZE || crc16(image) !== profile.crc) bad();
    return image;
  }

  async function checkChip(transport, quiet = false) {
    // READ_CRC of each single byte uniquely identifies the expected value.
    const id = [0x53, 0x20, 0xa0, 0x26];
    for (let i=0; i<id.length; i++) {
      const query = new Uint8Array(8);
      writeU32LE(query, 0, 0xbf80f220 + i);
      writeU32LE(query, 4, 1);
      const r = await transport.transact(4, query, 6000);
      if (r.length !== 2 || (r[0] | (r[1]<<8)) !== crc16([id[i]]))
        throw new Error(t("hub.stop"));
    }
    if (!quiet) logLine("DEVID 0x26A02053 · PIC32MX230F128H");
  }

  // Plan the whole image before erase. Escaped data and CRC count toward the limit.
  function packRecords(records) {
    const chunks = [];
    let current = new Uint8Array(0);
    for (const rec of records) {
      const next = Uint8Array.of(...current, ...rec);
      if (encodeFrame(Uint8Array.of(3, ...next)).length <= REPORT_SIZE) {
        current = next;
        continue;
      }
      if (encodeFrame(Uint8Array.of(3, ...rec)).length > REPORT_SIZE)
        throw new Error("HEX record exceeds one HID report");
      if (current.length) chunks.push(current);
      current = rec;
    }
    if (current.length) chunks.push(current);
    return chunks;
  }

  function writeU32LE(target, offset, value) {
    target[offset] = value & 0xff;
    target[offset + 1] = (value >>> 8) & 0xff;
    target[offset + 2] = (value >>> 16) & 0xff;
    target[offset + 3] = (value >>> 24) & 0xff;
  }

  // ---------------------------------------------------------------------------
  // Device connect
  // ---------------------------------------------------------------------------

  async function closeCurrent() {
    if (state.transport) {
      await state.transport.close();
      state.transport = null;
    }
    if (state.device) {
      try {
        await state.device.close();
      } catch (_) {}
      state.device = null;
    }
  }

  function hidFilter(productId) {
    // The Star 03 exposes several HID top-level collections with the same
    // VID/PID. Filter by the vendor usage page so the chooser only offers the
    // interface that carries the 64-byte DFU (or runtime control) reports.
    if (productId === DFU_PID) {
      return [{ vendorId: VENDOR_ID, productId, usagePage: 0xff00, usage: 0x01 }];
    }
    if (productId === RUNTIME_PID) {
      return [{ vendorId: VENDOR_ID, productId, usagePage: 0xff0a, usage: 0x01 }];
    }
    return [
      { vendorId: VENDOR_ID, productId: RUNTIME_PID, usagePage: 0xff0a, usage: 0x01 },
      { vendorId: VENDOR_ID, productId: DFU_PID, usagePage: 0xff00, usage: 0x01 },
    ];
  }

  function reportBytes(report) {
    let bits = 0;
    for (const item of report.items || []) {
      bits += (item.reportSize || 0) * (item.reportCount || 0);
    }
    return Math.ceil(bits / 8);
  }

  function isDfuInterface(device) {
    if (device.vendorId !== VENDOR_ID || device.productId !== DFU_PID) return false;
    return (device.collections || []).some((collection) =>
      (collection.outputReports || []).some((report) => reportBytes(report) >= 64)
    );
  }

  async function knownHidDevice(productId = null) {
    if (!navigator.hid.getDevices) return null;
    const devices = (await navigator.hid.getDevices()).filter(d => d.vendorId === VENDOR_ID);
    if (productId === DFU_PID) return devices.find(isDfuInterface) || null;
    if (productId === RUNTIME_PID) {
      return devices.find((d) => d.productId === RUNTIME_PID) || null;
    }
    return devices.find(isDfuInterface) || devices.find((d) => d.productId === RUNTIME_PID) || null;
  }

  let autoConnectToken = 0;

  function cancelAutoConnect() {
    autoConnectToken += 1;
  }

  async function findKnownDevice(targetPid = null) {
    if (!navigator.hid.getDevices) return null;
    const devices = (await navigator.hid.getDevices()).filter(d => d.vendorId === VENDOR_ID);
    if (targetPid === DFU_PID) return devices.find(isDfuInterface) || null;
    if (targetPid === RUNTIME_PID) return devices.find((d) => d.productId === RUNTIME_PID) || null;
    return devices.find((d) => d.productId === RUNTIME_PID) || devices.find(isDfuInterface) || null;
  }

  async function autoConnectKnown({ targetPid = null, timeout = 0, delay = 0 } = {}) {
    if (!linuxFlash || state.userDisconnected) return false;
    const token = ++autoConnectToken;
    if (delay) await sleep(delay);
    const deadline = performance.now() + timeout;

    while (token === autoConnectToken) {
      if (state.userDisconnected || state.busy || state.mode === "flashing") return false;
      if (state.device && state.transport) return false;

      let dev = null;
      try {
        dev = await findKnownDevice(targetPid);
      } catch (_) {
        return false;
      }
      if (token !== autoConnectToken) return false;

      if (dev) {
        state.busy = true;
        render();
        try {
          await closeCurrent();
          state.device = dev;
          if (dev.productId === DFU_PID) {
            await openDfuTransport(dev);
            setMode("dfu");
          } else {
            state.expectDisconnect = false;
            state.firmwareLabel = null;
            if (state.successInfo && !state.successInfo.ready) {
              state.successInfo.ready = true;
              scheduleSuccessHide(SUCCESS_HIDE_MS);
            }
            setMode("runtime");
            refreshFirmwareLabel();
          }
          return true;
        } catch (err) {
          console.warn("Star03: automatic reconnect failed", err);
          try {
            await closeCurrent();
          } catch (_) {}
        } finally {
          state.busy = false;
          render();
        }
      }

      if (performance.now() >= deadline) return false;
      await sleep(400);
    }
    return false;
  }

  async function requestHidDevice(productId = null) {
    const filters = hidFilter(productId);
    const devices = await navigator.hid.requestDevice({ filters });
    if (!devices || devices.length === 0) return null;
    if (productId === DFU_PID) return devices.find(isDfuInterface) || devices[0];
    return devices[0];
  }

  async function knownUsbDevice(productId) {
    if (!navigator.usb.getDevices) return null;
    const devices = await navigator.usb.getDevices();
    return devices.find((d) => d.vendorId === VENDOR_ID && d.productId === productId) || null;
  }

  // Runtime firmware version is exposed as a vendor USB string descriptor
  // (index 4), the same source xppen-tools info prints. CFW does not rewrite
  // this descriptor, so it identifies the base firmware, not the CFW profile.
  let firmwareReadToken = 0;

  async function readFirmwareString() {
    if (!usbSupported || !navigator.usb.getDevices) return null;
    let usb = null;
    let opened = false;
    try {
      const devices = await navigator.usb.getDevices();
      usb = devices.find((d) => d.vendorId === VENDOR_ID && d.productId === RUNTIME_PID) || null;
      if (!usb) return null;
      if (!usb.opened) {
        await usb.open();
        opened = true;
      }
      const res = await Promise.race([
        usb.controlTransferIn(
          {
            requestType: "standard",
            recipient: "device",
            request: 6,
            value: 0x0300 | FIRMWARE_STRING_INDEX,
            index: USB_LANG_EN,
          },
          255
        ),
        sleep(1500).then(() => null),
      ]);
      if (!res || res.status !== "ok" || !res.data) return null;
      const data = new Uint8Array(res.data.buffer, res.data.byteOffset, res.data.byteLength);
      if (data.length < 4 || data[0] < 4 || data[1] !== 0x03) return null;
      if (data.length < data[0] || data[0] % 2) return null;
      const end = data[0];
      let value = "";
      for (let i = 2; i + 1 < end; i += 2) {
        const code = data[i] | (data[i + 1] << 8);
        if (code < 0x20 || code === 0x7f) return null;
        value += String.fromCharCode(code);
      }
      value = value.replace(/\s+/g, " ").trim();
      return value ? value.slice(0, 64) : null;
    } catch (_) {
      return null;
    } finally {
      if (opened && usb) {
        try {
          await usb.close();
        } catch (_) {}
      }
    }
  }

  async function refreshFirmwareLabel() {
    const token = ++firmwareReadToken;
    const label = await readFirmwareString();
    if (token !== firmwareReadToken) return;
    if (state.mode !== "runtime" || !state.device || state.device.productId !== RUNTIME_PID) return;
    state.firmwareLabel = label;
    setInfo();
  }

  async function connectDevice() {
    if (!hidSupported) {
      toast(t("toast.webhidUnavailable"), true);
      showNativeModal();
      return;
    }
    if (state.busy) return;
    state.userDisconnected = false;
    cancelAutoConnect();
    state.busy = true;
    setMode("connecting");
    try {
      await closeCurrent();
      const wantedPid = state.awaitingDfu ? DFU_PID : null;
      const wasAwaiting = state.awaitingDfu;
      let dev = await knownHidDevice(wantedPid);
      if (!dev) dev = await requestHidDevice(wantedPid);
      if (!dev) {
        state.awaitingDfu = false;
        setMode("empty");
        toast(wasAwaiting ? t("toast.bootloaderNotSelected") : t("toast.noDevice"));
        return;
      }
      state.device = dev;
      if (dev.productId === DFU_PID) {
        await openDfuTransport(dev);
        setMode("dfu");
      } else if (dev.productId === RUNTIME_PID) {
        state.expectDisconnect = false;
        state.firmwareLabel = null;
        if (state.successInfo && !state.successInfo.ready) {
          state.successInfo.ready = true;
          scheduleSuccessHide(SUCCESS_HIDE_MS);
        }
        setMode("runtime");
        refreshFirmwareLabel();
      } else {
        setMode("error", t("toast.unexpectedPid", { pid: dev.productId.toString(16) }));
      }
    } catch (err) {
      if (err && err.name === "NotFoundError") {
        state.awaitingDfu = false;
        setMode("empty");
        toast(t("toast.noDevice"));
      } else {
        setMode("error", err.message || String(err));
      }
    } finally {
      state.busy = false;
      render();
    }
  }

  async function openDfuTransport(dev, quiet = false) {
    const outputReports = (dev.collections || []).flatMap((c) => c.outputReports || []);
    if (outputReports.length && !outputReports.some((r) => reportBytes(r) >= 64)) {
      throw new Error(t("error.wrongInterface"));
    }
    state.transport = new HidTransport(dev);
    await state.transport.open();
    state.expectDisconnect = false;
    state.awaitingDfu = false;
    if (quiet) return;
    logLine(t("log.connected", { name: dev.productName || t("device.bootloaderName"), pid: `${dev.vendorId.toString(16).padStart(4, "0").toUpperCase()}:${dev.productId.toString(16).padStart(4, "0").toUpperCase()}` }));
    setFlashStatus(t("status.bootloaderReady"));
    setProgress(0);
  }

  async function connectDfu() {
    if (!hidSupported) {
      showNativeModal();
      return;
    }
    if (state.busy) return;
    state.userDisconnected = false;
    cancelAutoConnect();
    state.busy = true;
    setMode("connecting");
    try {
      await closeCurrent();
      let dev = await knownHidDevice(DFU_PID);
      if (!dev) dev = await requestHidDevice(DFU_PID);
      if (!dev) {
        setMode("empty");
        toast(t("toast.noBootloaderDevice"));
        return;
      }
      state.device = dev;
      await openDfuTransport(dev);
      setMode("dfu");
    } catch (err) {
      if (err && err.name === "NotFoundError") {
        setMode("empty");
        toast(t("toast.noBootloader"));
      } else {
        setMode("error", err.message || String(err));
      }
    } finally {
      state.busy = false;
      render();
    }
  }

  const linuxFlash = !IS_WINDOWS && /Linux/.test(navigator.platform) &&
    !/Android/.test(navigator.userAgent) && hidSupported && usbSupported;
  const installBtn = $("#installBtn");
  const stageBtn = $("#stageBtn");
  const cancelStage = $("#cancelStage");

  // Each new USB permission needs its own user gesture.
  function gesture(label, action) {
    return new Promise((resolve, reject) => {
      const stop = () => {
        clearTimeout(timer);
        cancelStage.hidden = true;
        cancelStage.onclick = null;
        stageBtn.hidden = true;
        stageBtn.onclick = null;
      };
      const timer = setTimeout(() => { stop(); reject(new Error(t("status.stopped"))); }, 60000);
      cancelStage.hidden = false;
      cancelStage.onclick = () => {
        stop();
        reject(new Error(t("toast.flashCanceled")));
      };
      stageBtn.textContent = label;
      stageBtn.hidden = false;
      stageBtn.onclick = async () => {
        stop();
        try { resolve(await action()); } catch (err) { reject(err); }
      };
      stageBtn.scrollIntoView({block:"nearest"});
    });
  }

  function exportBackup(name, text) {
    const url = URL.createObjectURL(new Blob([text], {type:"application/octet-stream"}));
    const link = document.createElement("a");
    link.href = url;
    link.download = name;
    link.click();
    setTimeout(() => URL.revokeObjectURL(url), 30000);
  }

  async function showBackups() {
    const names = (await Star03Backup.list()).reverse();
    const target = $("#backupList");
    target.replaceChildren();
    for (const name of names) {
      const row = document.createElement("div");
      row.className = "backup-row";
      const download = document.createElement("button");
      download.className = "hex-link";
      download.type = "button";
      download.textContent = name;
      download.onclick = async () => {
        try {
          const text = await Star03Backup.get(name);
          if (!text) throw Error(t("backup.error"));
          exportBackup(name, text);
        } catch (err) { toast(restoreMessage(err), true); }
      };
      const restore = document.createElement("button");
      restore.className = "hex-link restore-link";
      restore.type = "button";
      restore.textContent = t("restore.item");
      restore.onclick = async () => {
        try {
          const text = await Star03Backup.get(name);
          if (!text) throw Error(t("backup.error"));
          chooseRestoreText(text, name);
        } catch (err) { toast(restoreMessage(err), true); }
      };
      row.append(download, restore);
      target.append(row);
    }
    $("#backups").hidden = !names.length;
  }

  async function backupCurrent(identity) {
    let stopped = false;
    const cancel = $("#cancelBackup");
    const ensure = () => { if (stopped) throw Error(t("toast.flashCanceled")); };
    cancel.onclick = () => { stopped = true; cancel.disabled = true; };
    cancel.disabled = false;
    try {
      const kind = await Star03Backup.capture({
        crc16,
        async reference() {
          const profile = FALLBACK_PROFILES.find(p => p.key === "g6n4");
          return validateImage(splitRecords(await loadFirmware(profile)),profile);
        },
        async read(offset, size) {
          ensure();
          if (offset < 0 || offset + size > APP_SIZE || ![2,2048,APP_SIZE].includes(size))
            throw Error(t("backup.error"));
          const query = new Uint8Array(8);
          writeU32LE(query, 0, APP_BASE + offset);
          writeU32LE(query, 4, size);
          const r = await state.transport.transact(4, query, 6000);
          if (r.length !== 2) throw Error(t("backup.error"));
          return r[0] | (r[1] << 8);
        },
        async reopen() {
          ensure();
          await closeCurrent();
          await bootSession(false, identity, true);
          ensure();
        },
        check: () => checkChip(state.transport, true),
        progress(value) {
          ensure();
          cancel.hidden = false;
          setProgress(value * 100);
          setFlashStatus(t("backup.reading", {n:Math.floor(value*100)}));
        },
        async save(text, crc) {
          ensure();
          const name = await Star03Backup.store(text, crc);
          ensure();
          await showBackups();
          exportBackup(name,text);
          logLine(t("backup.saved") + " " + name);
          if (!Star03Backup.matchesRevision(Star03Backup.parseHex(text, crc16).bytes))
            throw new Error(t("hub.stop"));
        }
      });
      ensure();
      if (kind === "hub") logLine(t("backup.hub"));
      else setFlashStatus(t("backup.saved"), "ok");
    } catch (err) {
      if (stopped) throw Error(t("toast.flashCanceled"));
      throw Error(t("backup.error") + " " + err.message);
    } finally {
      cancel.hidden = true;
      cancel.onclick = null;
      setProgress(0);
    }
  }

  async function bootSession(first, identity, copying = false) {
    const runtime = async () => (await navigator.usb.getDevices()).filter(d =>
      d.vendorId === VENDOR_ID && d.productId === RUNTIME_PID);
    let devices = await runtime();
    if (!first) {
      // READ_CRC also arms the bootloader's delayed reset, even for DEVID.
      // Wait for runtime to return. No erase is safe in the probe session.
      for (let i=0; !devices.length && i<70; i++) {
        await sleep(150);
        devices = await runtime();
      }
    }
    if (!devices.length) {
      await gesture(t("runtime.enter") + " · 0907", () => navigator.usb.requestDevice({
        filters:[{vendorId:VENDOR_ID,productId:RUNTIME_PID}]
      }));
      devices = await runtime();
    }
    const usb = devices[0];
    if (devices.length !== 1 || await knownHidDevice(DFU_PID) ||
        await readFirmwareString() !== "UG901_BPU1006_V11")
      throw new Error(t("hub.stop"));
    const key = JSON.stringify([usb.serialNumber,usb.productName,usb.deviceVersionMajor,usb.deviceVersionMinor]);
    if (!first && key !== identity.key) throw new Error(t("hub.stop"));
    identity.key = key;
    await usb.open();
    try {
      await Promise.race([usb.controlTransferIn({
        requestType:"standard",recipient:"device",request:6,value:0x03c8,index:USB_LANG_EN
      },12).catch(()=>null), sleep(4000)]);
    } finally { await usb.close().catch(()=>{}); }
    await sleep(1500);
    let dev = await knownHidDevice(DFU_PID);
    for (let i=0; !dev && i<(first ? 12 : 3); i++) {
      await sleep(150);
      dev = await knownHidDevice(DFU_PID);
    }
    if (!dev) dev = await gesture(t("connect.bootloader") + " · 1227", () => requestHidDevice(DFU_PID));
    if (!dev || !isDfuInterface(dev) || (await runtime()).length ||
        (await navigator.hid.getDevices()).filter(isDfuInterface).length !== 1)
      throw new Error(t("hub.stop"));
    state.device = dev;
    await openDfuTransport(dev, copying);
    await statusProbe(copying);
  }

  async function statusProbe(quiet = false) {
    const status = await state.transport.transact(1, []);
    if (!quiet) logLine(t("log.bootStatus", {value:hex(status)}));
    if (status.length !== 2 || status[0] !== 1 || status[1] !== 2)
      throw new Error(t("hub.stop"));
  }

  function restoreMessage(err) {
    return err && err.key
      ? t(err.key, err.vars)
      : (err && err.message ? err.message : String(err));
  }

  function chooseRestoreText(text, name) {
    state.restore = null;
    try {
      const image = Star03Backup.parseHex(text, crc16, name);
      if (!Star03Backup.matchesRevision(image.bytes)) throw Error(t("hub.stop"));
      validateImage(image.records, { crc: image.crc });
      state.restore = {
        name: String(name || "backup.hex"),
        records: image.records,
        bytes: image.bytes,
        crc: image.crc,
        crcHex: image.crcHex,
      };
      logLine(t("restore.log", { name: state.restore.name, crc: image.crcHex }));
      toast(t("restore.validated", { crc: image.crcHex }));
      render();
      return true;
    } catch (err) {
      const message = restoreMessage(err);
      logLine(t("log.error", { message }));
      toast(message, true);
      render();
      return false;
    }
  }

  async function importRestoreFile(file) {
    try {
      if (!file) return false;
      if (file.size > Star03Backup.MAX_HEX_BYTES) {
        const err = Error("too large");
        err.key = "restore.errBig";
        throw err;
      }
      const text = await file.text();
      return chooseRestoreText(text, file.name);
    } catch (err) {
      state.restore = null;
      const message = restoreMessage(err);
      logLine(t("log.error", { message }));
      toast(message, true);
      render();
      return false;
    }
  }

  async function flashImage(image, restore) {
    const chunks = packRecords(image.records);
    const recordBytes = image.records.reduce((n, r) => n + r.length, 0);
    logLine(t("log.loaded", { bytes: recordBytes, records: image.records.length, frames: chunks.length }));

    await closeCurrent();
    const identity = {};
    await bootSession(true, identity);
    await checkChip(state.transport);
    await backupCurrent(identity);
    await closeCurrent();
    await bootSession(false, identity);
    const confirm = restore
      ? t("restore.confirm") + " · " + image.crcHex
      : t("install.confirm") + " · " + image.key + " · " + image.crcHex;
    await gesture(confirm, () => statusProbe());
    logLine(t("log.erase"));
    await state.transport.transact(0x02, new Uint8Array(0), 15000);
    logLine(t("log.eraseOk"));
    await statusProbe();

    const total = chunks.length;
    logLine(t("log.programming", { total }));
    for (let n = 1; n <= total; n++) {
      const chunk = chunks[n - 1];
      try {
        await state.transport.transact(0x03, chunk, 15000);
      } catch (err) {
        // A failed write may have reached the bootloader. Never replay it blindly.
        throw new Error(t("log.program", { n, total }) + " · " + err.message);
      }

      setProgress(Math.round((n / total) * 90));
      if (n === 1 || n % 25 === 0 || n === total) {
        logLine(t("log.program", { n, total }));
        setFlashStatus(t("status.writing", { n, total }));
      }
    }

    logLine(t("log.verifyCrc"));
    const verify = new Uint8Array(8);
    writeU32LE(verify, 0, APP_BASE);
    writeU32LE(verify, 4, APP_SIZE);
    const crcResp = await state.transport.transact(0x04, verify, 15000);
    const got = crcResp.length >= 2 ? crcResp[0] | (crcResp[1] << 8) : -1;
    const gotHex = got >= 0 ? `0x${got.toString(16).padStart(4, "0").toUpperCase()}` : "—";
    logLine(t("log.deviceCrc", { got: gotHex, expected: image.crcHex }));
    if (got !== image.crc) {
      throw new Error(t("error.crcMismatch", { expected: image.crcHex, got: gotHex }));
    }
    setProgress(97);
    setFlashStatus(t("status.crcOk"), "ok");

    state.expectDisconnect = true;
    await state.transport.finalize();
    logLine(t("log.finalize"));
    setProgress(100);
    await sleep(1600);
    await closeCurrent();
    state.expectDisconnect = false;
    state.busy = false;
    state.successInfo = {
      profile: restore ? image.name : image.successLabel,
      crc: image.crcHex || "n/a",
      ready: false,
      restore: !!restore,
    };
    if (restore) state.restore = null;
    state.successLeaving = false;
    scheduleSuccessHide(SUCCESS_HIDE_PENDING_MS);
    setMode("done");
    setFlashStatus(t("status.success"), "ok");
    try {
      window.scrollTo({
        top: 0,
        behavior: window.matchMedia("(prefers-reduced-motion: reduce)").matches ? "auto" : "smooth",
      });
    } catch (_) {}
    autoConnectKnown({ targetPid: RUNTIME_PID, timeout: 9000, delay: 500 });
  }

  async function startFlash() {
    if (!linuxFlash || state.restore || state.mode !== "runtime" || state.busy) return;
    cancelAutoConnect();
    $("#transfer").hidden = false;
    const profile = selectedProfile();
    if (!profile) return;
    resetSuccess();
    state.busy = true;
    state.expectDisconnect = false;
    setMode("flashing");
    setProgress(0);
    setFlashStatus(t("status.loading"));
    if (ui.flashLog) ui.flashLog.textContent = "";
    logLine(t("log.profile", { key: profile.key, crc: profile.crc_hex }));

    try {
      const records = await loadFirmware(profile);
      const hexRecords = splitRecords(records);
      validateImage(hexRecords, profile);
      await flashImage({
        records: hexRecords,
        crc: profile.crc,
        crcHex: profile.crc_hex,
        key: profile.key,
        successLabel: profileDisplay(profile).name,
      }, false);
    } catch (err) {
      const message = err.message || String(err);
      logLine(t("log.error", { message }));
      setFlashStatus(t("status.stopped"), "err");
      await closeCurrent();
      setMode("error", message);
    } finally {
      state.busy = false;
      render();
    }
  }

  async function startRestore() {
    if (!linuxFlash || state.busy) return;
    const image = state.restore;
    if (!image) return;
    if (state.mode !== "runtime") {
      toast(t("restore.connect"));
      return;
    }
    cancelAutoConnect();
    $("#transfer").hidden = false;
    resetSuccess();
    state.busy = true;
    state.expectDisconnect = false;
    setMode("flashing");
    setProgress(0);
    setFlashStatus(t("status.loading"));
    if (ui.flashLog) ui.flashLog.textContent = "";
    logLine(t("restore.log", { name: image.name, crc: image.crcHex }));

    try {
      validateImage(image.records, { crc: image.crc });
      await flashImage({
        records: image.records,
        crc: image.crc,
        crcHex: image.crcHex,
        key: "backup",
        name: image.name,
      }, true);
    } catch (err) {
      const message = restoreMessage(err);
      logLine(t("log.error", { message }));
      setFlashStatus(t("status.stopped"), "err");
      await closeCurrent();
      setMode("error", message);
    } finally {
      state.busy = false;
      render();
    }
  }

  // ---------------------------------------------------------------------------
  async function downloadHex() {
    const profile = selectedProfile();
    if (!profile || state.busy) return;
    ui.flashBtn.disabled = true;
    try {
      const records = splitRecords(await loadFirmware(profile));
      validateImage(records, profile);
      const text = records.map(row => ":" + Array.from(row, b =>
        b.toString(16).padStart(2,"0").toUpperCase()).join("")).join("\n") + "\n";
      const url = URL.createObjectURL(new Blob([text], {type:"application/octet-stream"}));
      const a = document.createElement("a");
      a.download = "star03-" + profile.key + ".hex";
      a.href = url;
      a.click();
      setTimeout(() => URL.revokeObjectURL(url), 30000);
    } catch (err) {
      toast(err.message, true);
    } finally {
      ui.flashBtn.disabled = state.busy;
    }
  }

  // ---------------------------------------------------------------------------
  // Disconnect / events
  // ---------------------------------------------------------------------------

  function handleDisconnect(event) {
    if (!state.device || event.device !== state.device) return;
    state.device = null;
    state.transport = null;
    if (state.mode === "flashing" || state.expectDisconnect) {
      // The DFU device disappears on finalize; the flash flow will finish.
      return;
    }
    if (state.mode === "dfu" || state.mode === "runtime") {
      setMode("empty");
      toast(t("toast.tabletDisconnected"));
      autoConnectKnown({ timeout: 3000, delay: 250 });
    }
  }

  function handleConnect(event) {
    const dev = event.device;
    if (!dev || dev.vendorId !== VENDOR_ID) return;
    if (dev.productId !== RUNTIME_PID && dev.productId !== DFU_PID) return;
    if (state.userDisconnected || state.busy || state.mode === "flashing") return;
    if (state.device && state.transport) return;
    autoConnectKnown({
      targetPid: dev.productId,
      timeout: 3500,
      delay: 250,
    });
  }

  function disconnectClicked() {
    if (state.busy || state.mode === "flashing") return;
    state.userDisconnected = true;
    resetSuccess();
    cancelAutoConnect();
    closeCurrent();
    state.device = null;
    state.transport = null;
    state.expectDisconnect = false;
    setMode("empty");
    toast(t("toast.disconnected"));
  }

  // ---------------------------------------------------------------------------
  // Modal / boot
  // ---------------------------------------------------------------------------

  function showNativeModal() {
    if (!IS_WINDOWS) return showGuideModal();
    hideGuideModal();
    if (ui.nativeModal) ui.nativeModal.hidden = false;
  }

  function hideNativeModal() {
    if (ui.nativeModal) ui.nativeModal.hidden = true;
  }

  function setGuideTab(tab) {
    for (const button of ui.guideTabs) {
      const active = button.dataset.guideTab === tab;
      button.classList.toggle("active", active);
      button.setAttribute("aria-selected", active ? "true" : "false");
    }
    for (const panel of ui.guidePanels) {
      panel.hidden = panel.dataset.guidePanel !== tab;
    }
  }

  function showGuideModal() {
    closeLangMenu();
    closeDownloadMenu();
    hideNativeModal();
    if (!ui.guideModal) return;
    setGuideTab(IS_WINDOWS ? "win" : "linux");
    ui.guideModal.hidden = false;
  }

  function hideGuideModal() {
    if (ui.guideModal) ui.guideModal.hidden = true;
  }

  async function copyGuideCommand() {
    if (!ui.guideUdev) return;
    const text = ui.guideUdev.textContent || "";
    try {
      await navigator.clipboard.writeText(text);
      toast(t("guide.copied"));
    } catch (_) {
      const range = document.createRange();
      range.selectNodeContents(ui.guideUdev);
      const selection = window.getSelection();
      selection.removeAllRanges();
      selection.addRange(range);
      try {
        document.execCommand("copy");
        toast(t("guide.copied"));
      } catch (_) {
        toast(t("guide.copyManual"), true);
      }
    }
  }

  function versionTuple(value) {
    return String(value || "")
      .replace(/^v/i, "")
      .split(".")
      .map((part) => parseInt(part, 10) || 0);
  }

  function versionIsNewer(remote, local) {
    const a = versionTuple(remote);
    const b = versionTuple(local);
    for (let i = 0; i < 3; i++) {
      if ((a[i] || 0) > (b[i] || 0)) return true;
      if ((a[i] || 0) < (b[i] || 0)) return false;
    }
    return false;
  }

  function renderChangelog() {
    if (!ui.changelogList) return;
    const info = state.versionInfo;
    const version = info?.version || APP_VERSION;
    if (ui.changelogVersion) ui.changelogVersion.textContent = `v${version}`;
    if (ui.changelogDate) ui.changelogDate.textContent = info?.date ? ` · ${info.date}` : "";
    const notes = info?.notes?.[lang] || info?.notes?.en || [];
    ui.changelogList.innerHTML = "";
    if (!notes.length) {
      const item = document.createElement("li");
      item.textContent = t("changelog.error");
      ui.changelogList.append(item);
    } else {
      for (const note of notes) {
        const item = document.createElement("li");
        item.textContent = note;
        ui.changelogList.append(item);
      }
    }
    if (ui.changelogLink) {
      const url = info?.url || "";
      ui.changelogLink.hidden = !url;
      if (url) ui.changelogLink.href = url;
    }
    if (ui.repoLink) {
      const repo = info?.repo || "";
      ui.repoLink.hidden = !repo;
      if (repo) ui.repoLink.href = repo;
    }
  }

  function openChangelog() {
    closeLangMenu();
    closeDownloadMenu();
    hideGuideModal();
    hideNativeModal();
    renderChangelog();
    if (ui.changelogModal) ui.changelogModal.hidden = false;
  }

  function hideChangelog() {
    if (ui.changelogModal) ui.changelogModal.hidden = true;
  }

  async function loadVersion() {
    if (ui.versionLabel) ui.versionLabel.textContent = `v${APP_VERSION}`;
    try {
      const res = await fetch(`version.json?ts=${Date.now()}`, { cache: "no-store" });
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      const info = await res.json();
      state.versionInfo = info;
      renderChangelog();
      const remote = String(info.version || "");
      const newer = versionIsNewer(remote, APP_VERSION);
      if (ui.updateBanner) {
        if (!newer) {
          state.updateDismissed = false;
          state.lastUpdateVersion = "";
          ui.updateBanner.hidden = true;
        } else {
          if (state.lastUpdateVersion !== remote) {
            state.lastUpdateVersion = remote;
            state.updateDismissed = false;
          }
          if (!state.updateDismissed) {
            if (ui.updateVersion) ui.updateVersion.textContent = `v${remote}`;
            ui.updateBanner.hidden = false;
          }
        }
      }
    } catch (err) {
      console.warn("Star03: version.json unavailable", err);
      if (ui.versionLabel) ui.versionLabel.textContent = `v${APP_VERSION}`;
    }
  }

  function startVersionPoll() {
    window.setInterval(() => {
      if (document.visibilityState === "visible") loadVersion();
    }, VERSION_POLL_MS);
    document.addEventListener("visibilitychange", () => {
      if (document.visibilityState === "visible") loadVersion();
    });
  }

  async function loadManifest() {
    try {
      const res = await fetch("firmware/manifest.json?v=61");
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      const manifest = await res.json();
      const matches = Array.isArray(manifest.profiles) &&
        manifest.profiles.length === FALLBACK_PROFILES.length &&
        FALLBACK_PROFILES.every((expected, i) =>
          Object.keys(expected).every(k => manifest.profiles[i]?.[k] === expected[k]));
      if (!matches) throw new Error("Firmware catalog mismatch");
      state.profiles = manifest.profiles;
    } catch (err) {
      console.warn("Star03: using fallback profile list", err);
      state.profiles = FALLBACK_PROFILES;
      toast(t("toast.manifestError"), true);
    }
    renderProfiles();
    render();
  }

  function init() {
    if (!window.isSecureContext) {
      toast(t("toast.insecure"), true);
    }

    const probe = $("#revisionCheck");
    const report = $("#revisionReport");
    probe.hidden = !linuxFlash;
    probe.onclick = async () => {
      if (state.busy) return;
      probe.disabled = true;
      state.busy = true;
      report.textContent = "";
      try {
        await navigator.usb.requestDevice({filters:[{vendorId:VENDOR_ID,productId:RUNTIME_PID}]});
        const devices = (await navigator.usb.getDevices()).filter(d =>
          d.vendorId === VENDOR_ID && d.productId === RUNTIME_PID);
        if (devices.length !== 1) throw Error(t("hub.stop"));
        const id = await readFirmwareString();
        if (!id) throw Error(t("hub.stop"));
        report.textContent = "28BD:0907 · " + id + " · " +
          t(id === "UG901_BPU1006_V11" ? "check.match" : "hub.stop");
        state.firmwareLabel = id;
        setInfo();
      } catch (err) {
        report.textContent = err.name === "NotFoundError" ? t("toast.noDevice") : err.message;
      } finally {
        state.busy = false;
        probe.disabled = false;
        render();
      }
    };
    ui.connectBtn?.addEventListener("click", connectDevice);
    ui.dfuBtn?.addEventListener("click", connectDfu);

    ui.connectDfuBtn?.addEventListener("click", connectDfu);
    installBtn.addEventListener("click", startFlash);
    window.addEventListener("beforeunload", event => {
      if (state.mode === "flashing") {
        event.preventDefault();
        event.returnValue = true;
      }
    });
    ui.flashBtn?.addEventListener("click", downloadHex);
    ui.restorePick?.addEventListener("click", () => ui.restoreFile?.click());
    ui.restoreFile?.addEventListener("change", async () => {
      const file = ui.restoreFile.files && ui.restoreFile.files[0];
      ui.restoreFile.value = "";
      if (file) await importRestoreFile(file);
    });
    ui.restoreBtn?.addEventListener("click", startRestore);
    ui.restoreClear?.addEventListener("click", () => {
      if (state.busy) return;
      state.restore = null;
      render();
    });
    ui.disconnectBtn?.addEventListener("click", disconnectClicked);
    ui.successClose?.addEventListener("click", dismissSuccess);
    ui.successBanner?.addEventListener("animationend", (event) => {
      if (event.animationName === "success-out") finishSuccessDismiss();
    });
    ui.linuxBrowser?.addEventListener("click", () => {
      showGuideModal();
      setGuideTab("linux");
    });
    for (const link of $$(".donate-btn")) {
      link.addEventListener("click", (event) => {
        const href = link.getAttribute("href");
        if (!href || href === "#") {
          event.preventDefault();
          toast(t("donate.soon"));
        }
      });
    }
    ui.modalClose?.addEventListener("click", hideNativeModal);
    ui.nativeModal?.addEventListener("click", (event) => {
      if (event.target === ui.nativeModal) hideNativeModal();
    });
    ui.guideBtn?.addEventListener("click", showGuideModal);
    ui.guideClose?.addEventListener("click", hideGuideModal);
    ui.guideModal?.addEventListener("click", (event) => {
      if (event.target === ui.guideModal) hideGuideModal();
    });
    for (const tab of ui.guideTabs) {
      tab.addEventListener("click", () => setGuideTab(tab.dataset.guideTab));
    }
    ui.guideCopy?.addEventListener("click", copyGuideCommand);
    ui.changelogBtn?.addEventListener("click", openChangelog);
    ui.changelogClose?.addEventListener("click", hideChangelog);
    ui.changelogModal?.addEventListener("click", (event) => {
      if (event.target === ui.changelogModal) hideChangelog();
    });
    ui.updateDetails?.addEventListener("click", openChangelog);
    ui.updateClose?.addEventListener("click", () => {
      state.updateDismissed = true;
      if (ui.updateBanner) ui.updateBanner.hidden = true;
    });

    ui.langBtn?.addEventListener("click", (event) => {
      event.stopPropagation();
      if (ui.langMenu.hidden) openLangMenu();
      else closeLangMenu();
    });
    ui.langMenu?.addEventListener("click", (event) => {
      const option = event.target.closest("[data-lang]");
      if (option) setLanguage(option.dataset.lang);
    });
    ui.downloadBtn?.addEventListener("click", (event) => {
      event.stopPropagation();
      if (ui.downloadMenu.hidden) openDownloadMenu();
      else closeDownloadMenu();
    });
    ui.downloadMenu?.addEventListener("click", (event) => {
      if (event.target.closest("a[download]")) closeDownloadMenu();
    });
    document.addEventListener("click", (event) => {
      if (!event.target.closest(".lang-wrap")) closeLangMenu();
      if (!event.target.closest(".download-wrap")) closeDownloadMenu();
    });
    document.addEventListener("keydown", (event) => {
      if (event.key === "Escape") {
        closeLangMenu();
        closeDownloadMenu();
        hideGuideModal();
        hideNativeModal();
        hideChangelog();
      }
    });
    document.addEventListener("visibilitychange", () => {
      if (document.visibilityState !== "visible") return;
      if (state.userDisconnected || state.busy || state.device) return;
      if (state.mode !== "empty" && state.mode !== "done") return;
      autoConnectKnown({ timeout: 2000, delay: 100 });
    });

    if (hidSupported) {
      navigator.hid.addEventListener("disconnect", handleDisconnect);
      navigator.hid.addEventListener("connect", handleConnect);
    }

    applyLanguage();
    loadManifest();
    loadVersion();
    startVersionPoll();
    if (linuxFlash) showBackups().catch(() => {});
    if (linuxFlash) autoConnectKnown({ timeout: 3000, delay: 250 });
  }

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", init);
  } else {
    init();
  }
})();
