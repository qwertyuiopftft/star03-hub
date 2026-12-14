(() => {
  "use strict";

  const VENDOR_ID = 0x28bd;
  const RUNTIME_PID = 0x0907;
  const DFU_PID = 0x1227;
  const APP_BASE = 0x9d006000;
  const APP_SIZE = 0x19000;
  // The resident bootloader accepts at most 11 Intel HEX records per framed
  // command. All 16-byte data records are 21 bytes, so 231 bytes is the
  // largest payload the stock updater ever sends.
  const CHUNK = 231;
  const REPORT_SIZE = 64;
  // Vendor firmware string descriptor (same source as xppen-tools info).
  // CFW does not rewrite it; profile/CRC identification needs DFU.
  const FIRMWARE_STRING_INDEX = 4;
  const USB_LANG_EN = 0x0409;
  const SUCCESS_HIDE_MS = 8000;
  const SUCCESS_HIDE_PENDING_MS = 15000;
  const APP_VERSION = "0.5.2";
  const VERSION_POLL_MS = 5 * 60 * 1000;
  // WebUSB cannot claim the tablet's HID interfaces on Windows, so the
  // browser-side DFU entry only works on Linux. Windows users get the native
  // flasher instead.
  const IS_WINDOWS =
    /Windows|Win32|Win64/i.test(navigator.userAgent || "") ||
    (navigator.userAgentData && navigator.userAgentData.platform === "Windows");

  const TRANSLATIONS = {
    en: {
      "hub.revision": "Hardware check",
      "hub.check": "Model names alone cannot identify the board. Keep the pen 5 cm away. Stop if the chip ID does not match.",
      "hub.driver": "Close the driver before updating. Restart it when the tablet reconnects. Keep your area and rotation. Disable filters to test raw input.",
      "hub.offline": "Offline site",
      "hub.win": "Download for Windows · beta",
      "hub.setup": "Extract the ZIP, then run flash.bat. Python 3.8+ with Tk is required.",
      "hub.stop": "Check the revision first. Stop if the ID is missing or different.",
      "page.title": "Star03 HUB: Web Flasher",
      "top.download": "Download for platform",
      "top.language": "Language",
      "download.soon": "coming soon",
      "download.native": "Native flasher",
      "download.nativeMeta": "all builds",
      "empty.title": "Tablet not connected",
      "empty.body": "XP-Pen Star 03 v2 / UGEE M708 V2. The browser will ask for HID access.",
      "empty.dfuTitle": "Waiting for bootloader",
      "empty.dfuBody": "The tablet is switching to 28BD:1227.",
      "unsupported.title.browser": "Browser not supported",
      "unsupported.title.https": "HTTPS is required",
      "unsupported.body.browser": "WebHID and WebUSB are unavailable. Open the page in Chrome or Edge.",
      "unsupported.body.https": "WebHID and WebUSB work only over HTTPS or localhost. Open the secure URL.",
      "connecting.title": "Waiting for device…",
      "connecting.body": "Select the tablet in the Chrome prompt. If it is missing, close OpenTabletDriver or the XP-Pen driver and reconnect USB.",
      "runtime.title": "Firmware update",
      "runtime.body": "Enter bootloader mode to change firmware.",
      "dfu.title": "Ready to flash",
      "dfu.body": "3-second countdown before writing.",
      "flashing.title": "Update in progress",
      "flashing.body": "Do not unplug the tablet or close this tab.",
      "done.title": "Update complete",
      "done.body": "The tablet will reconnect automatically. To roll back, select v10 or stock.",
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
      "success.close": "Dismiss notification",
      "info.profile": "Profile",
      "device.bootloaderName": "XP-Pen bootloader",
      "inner.title": "Recovery",
      "inner.body": "Use the bootloader to finish an interrupted update.",
      "inner.button": "Continue update",
      "runtime.enter": "Enter bootloader",
      "runtime.connect": "Already in DFU",
      "runtime.hint": "After switching, select 28BD:1227 in Chrome.",
      "runtime.winNote": "WebUSB cannot switch this HID tablet to DFU on Windows. Download the native flasher: flash.bat enters DFU and flashes the firmware by itself.",
      "runtime.winDownload": "Download Windows flasher",
      "flash.profileLabel": "Firmware profile",
      "flash.update": "Update firmware",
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
      "connect.device": "Connect device",
      "connect.bootloader": "Connect bootloader",
      "connect.again": "Connect again",
      "connect.webhidUnavailable": "Connect device",
      "connect.openHttps": "Connect device",
      "tag.recommended": "recommended",
      "tag.experimental": "experimental",
      "donate.label": "Support the project",
      "donate.soon": "Donation link coming soon",
      "guide.button": "Setup guide",
      "guide.title": "Setup guide",
      "guide.sub": "Chrome or Edge over HTTPS. Close OpenTabletDriver or the XP-Pen driver if the tablet is not in the browser picker.",
      "guide.windows": "Windows",
      "guide.linux": "Linux",
      "guide.win1": "Install Python 3.8+ (enable “Add Python to PATH”), download the Windows archive and extract it.",
      "guide.win2": "Lift the pen 5 cm away. Run flash.bat and click Check tablet.",
      "guide.win3": "Select p8 for raw input with pressure. Confirm only after lifting the pen.",
      "guide.win4": "Check the revision first. Stop if the ID is missing or different.",
      "guide.win5": "The browser cannot enter DFU on Windows. After a manual xppen-tools.exe dfu --runtime-pid 0907 you can still click “Already in DFU” on this page.",
      "guide.linux1": "Open the hosted page in Chrome or Chromium over HTTPS.",
      "guide.linux2": "Run the command below once. It grants your user access to the tablet and its bootloader.",
      "guide.linux3": "Replug the tablet and reload the page.",
      "guide.linux4": "Stop OpenTabletDriver while flashing; start it again afterwards.",
      "guide.copy": "Copy command",
      "guide.copied": "Copied",
      "guide.copyManual": "Press Ctrl+C to copy",
      "guide.linuxNote": "The rule is written to /etc/udev/rules.d/70-star03-browser.rules. If you already have a 70-wacom-browser.rules, you can append these lines to it instead.",
      "guide.macos": "macOS: WebHID/WebUSB is not supported for this tablet yet. Use the native flasher when the macOS build is available.",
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
      "modal.winMeta": "ZIP, Python 3.8+",
      "modal.linuxMeta": "tar.gz, Python 3.8+",
      "modal.macMeta": "tar.gz, Python 3.8+",
      "modal.universal": "Universal",
      "modal.allMeta": "ZIP, all platforms",
      "modal.browserNote": "<strong>Browser flasher:</strong> Chrome/Edge and HTTPS or localhost. The OS must allow WebUSB access to HID devices.",
      "modal.manualNote": "<strong>Manual DFU:</strong> switch the tablet to bootloader mode (28BD:1227), then reload the page. If it does not connect automatically, use Recovery on the main screen.",
      "toast.webhidUnavailable": "WebHID unavailable.",
      "toast.usbUnavailable": "WebUSB unavailable. Use the native flasher.",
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
      "toast.bootloaderRequested": "Bootloader not found. On Windows, run xppen-tools.exe dfu --runtime-pid 0907, then click “Already in DFU”.",
      "toast.updateFailed": "Update failed.",
      "toast.unexpectedPid": "Unexpected product ID: 0x{pid}.",
      "error.couldNotEnterDfu": "Could not enter DFU: {message}",
      "error.wrongInterface": "This HID interface has no 64-byte output report. Reconnect and choose the vendor interface, not the pen or express-key interface.",
      "error.webusbOpen": "Chrome cannot open the tablet over USB ({message}). WebUSB is blocked for this HID device; use the native flasher to enter DFU.",
      "error.crcMismatch": "CRC mismatch: expected {expected}, got {got}. Do not unplug; retry the update.",
      "error.transactionPending": "Another HID request is still running.",
      "error.timeout": "Command {cmd} timed out.",
      "error.firmwareLoad": "Could not load {file}: HTTP {status}.",
      "error.firmwareEmpty": "Firmware file is empty.",
      "error.firmwareTruncated": "Firmware file is truncated.",
    },
    ru: {
      "hub.revision": "Проверка ревизии",
      "hub.check": "По названию модели нельзя определить плату. Уберите перо минимум на 5 см. Если код чипа отличается, остановитесь.",
      "hub.driver": "Перед прошивкой закройте драйвер. Когда планшет снова подключится, запустите его. Сохраните свою область и поворот. Для проверки отключите фильтры.",
      "hub.offline": "Сайт без интернета",
      "hub.win": "Скачать для Windows · бета",
      "hub.setup": "Распакуйте ZIP и запустите flash.bat. Нужен Python 3.8+ с Tk.",
      "hub.stop": "Сначала проверьте ревизию. Если код не прочитан или отличается, остановитесь.",
      "page.title": "Star03 HUB: веб-прошивальщик",
      "top.download": "Скачать для платформы",
      "top.language": "Язык",
      "download.soon": "скоро",
      "download.native": "Нативный прошивальщик",
      "download.nativeMeta": "все сборки",
      "empty.title": "Планшет не подключён",
      "empty.body": "XP-Pen Star 03 v2 / UGEE M708 V2. Браузер запросит доступ к HID.",
      "empty.dfuTitle": "Ожидание загрузчика",
      "empty.dfuBody": "Планшет переключается на 28BD:1227.",
      "unsupported.title.browser": "Браузер не поддерживается",
      "unsupported.title.https": "Нужен HTTPS",
      "unsupported.body.browser": "WebHID и WebUSB недоступны. Откройте страницу в Chrome или Edge.",
      "unsupported.body.https": "WebHID и WebUSB работают только по HTTPS или на localhost. Откройте защищённый адрес.",
      "connecting.title": "Ожидание устройства…",
      "connecting.body": "Выберите планшет в окне Chrome. Если его нет в списке, закройте OpenTabletDriver или драйвер XP-Pen и переподключите USB.",
      "runtime.title": "Обновление прошивки",
      "runtime.body": "Переведите планшет в режим загрузчика, чтобы сменить прошивку.",
      "dfu.title": "Готов к прошивке",
      "dfu.body": "Перед записью идёт 3-секундный отсчёт.",
      "flashing.title": "Идёт обновление",
      "flashing.body": "Не отключайте планшет и не закрывайте вкладку.",
      "done.title": "Прошивка обновлена",
      "done.body": "Планшет подключится автоматически. Для отката выберите v10 или stock.",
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
      "success.close": "Закрыть уведомление",
      "info.profile": "Профиль",
      "device.bootloaderName": "Загрузчик XP-Pen",
      "inner.title": "Восстановление",
      "inner.body": "Завершите прерванное обновление через загрузчик.",
      "inner.button": "Продолжить обновление",
      "runtime.enter": "Перейти в загрузчик",
      "runtime.connect": "Уже в загрузчике (DFU)",
      "runtime.hint": "После перехода выберите 28BD:1227 в окне Chrome.",
      "runtime.winNote": "WebUSB не может перевести этот HID-планшет в DFU на Windows. Скачайте нативный флешер: flash.bat сам переведёт планшет в DFU и прошьёт его.",
      "runtime.winDownload": "Скачать флешер для Windows",
      "flash.profileLabel": "Профиль прошивки",
      "flash.update": "Обновить прошивку",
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
      "connect.device": "Подключить устройство",
      "connect.bootloader": "Подключить загрузчик",
      "connect.again": "Подключить снова",
      "connect.webhidUnavailable": "Подключить устройство",
      "connect.openHttps": "Подключить устройство",
      "tag.recommended": "рекомендуется",
      "tag.experimental": "экспериментально",
      "donate.label": "Поддержать проект",
      "donate.soon": "Донат-ссылка скоро появится",
      "guide.button": "Как подключить",
      "guide.title": "Как подключить",
      "guide.sub": "Chrome или Edge, HTTPS. Закройте OpenTabletDriver или драйвер XP-Pen, если планшета нет в окне выбора.",
      "guide.windows": "Windows",
      "guide.linux": "Linux",
      "guide.win1": "Установите Python 3.8+ (включите «Add Python to PATH»), скачайте Windows-архив и распакуйте его.",
      "guide.win2": "Уберите перо на 5 см. Запустите flash.bat и нажмите Check tablet.",
      "guide.win3": "Выберите p8 для работы с нажатием без сглаживания. Перед подтверждением уберите перо.",
      "guide.win4": "Сначала проверьте ревизию. Если код не прочитан или отличается, остановитесь.",
      "guide.win5": "Вход в DFU через WebUSB на Windows не работает. После ручного xppen-tools.exe dfu --runtime-pid 0907 можно нажать «Уже в загрузчике (DFU)» на этой странице.",
      "guide.linux1": "Откройте сайт в Chrome или Chromium по HTTPS.",
      "guide.linux2": "Выполните команду ниже один раз. Она даёт вашему пользователю доступ к планшету и загрузчику.",
      "guide.linux3": "Переподключите планшет и обновите страницу.",
      "guide.linux4": "Остановите OpenTabletDriver на время прошивки; после — запустите снова.",
      "guide.copy": "Скопировать команду",
      "guide.copied": "Скопировано",
      "guide.copyManual": "Нажмите Ctrl+C, чтобы скопировать",
      "guide.linuxNote": "Правило пишется в /etc/udev/rules.d/70-star03-browser.rules. Если у вас уже есть 70-wacom-browser.rules, эти строки можно добавить туда.",
      "guide.macos": "macOS: WebHID/WebUSB для этого планшета пока не поддерживается. Используйте нативный прошивальщик, когда появится сборка для macOS.",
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
      "modal.winMeta": "ZIP, Python 3.8+",
      "modal.linuxMeta": "tar.gz, Python 3.8+",
      "modal.macMeta": "tar.gz, Python 3.8+",
      "modal.universal": "Универсальный",
      "modal.allMeta": "ZIP, все платформы",
      "modal.browserNote": "<strong>Веб-прошивальщик:</strong> Chrome/Edge и HTTPS или localhost. ОС должна разрешать WebUSB для HID-устройств.",
      "modal.manualNote": "<strong>Ручной DFU:</strong> переведите планшет в режим загрузчика (28BD:1227) и перезагрузите страницу. Если он не подключится сам, используйте блок «Восстановление» на главном экране.",
      "toast.webhidUnavailable": "WebHID недоступен.",
      "toast.usbUnavailable": "WebUSB недоступен. Используйте нативный прошивальщик.",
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
      "toast.bootloaderRequested": "Загрузчик не найден. На Windows запустите xppen-tools.exe dfu --runtime-pid 0907, затем нажмите «Уже в загрузчике (DFU)».",
      "toast.updateFailed": "Ошибка обновления.",
      "toast.unexpectedPid": "Неизвестный ID устройства: 0x{pid}.",
      "error.couldNotEnterDfu": "Не удалось войти в DFU: {message}",
      "error.wrongInterface": "У этого HID-интерфейса нет 64-байтного выходного отчёта. Переподключитесь и выберите vendor-интерфейс, а не интерфейс пера или кнопок.",
      "error.webusbOpen": "Chrome не может открыть планшет по USB ({message}). WebUSB заблокирован для этого HID-устройства; используйте нативный прошивальщик для входа в DFU.",
      "error.crcMismatch": "Несовпадение CRC: ожидается {expected}, получено {got}. Не отключайте планшет, повторите обновление.",
      "error.transactionPending": "Предыдущий HID-запрос ещё выполняется.",
      "error.timeout": "Команда {cmd} не ответила.",
      "error.firmwareLoad": "Не удалось загрузить {file}: HTTP {status}.",
      "error.firmwareEmpty": "Файл прошивки пуст.",
      "error.firmwareTruncated": "Файл прошивки обрезан.",
    },
    zh: {
      "hub.revision": "硬件检查",
      "hub.check": "仅凭型号无法确认硬件版本。请将笔移离数位板至少 5 厘米。芯片编号不符时请停止。",
      "hub.driver": "更新前关闭驱动程序，设备重新连接后再启动。保留工作区域和旋转设置，测试原始输入时关闭滤波器。",
      "hub.offline": "离线网站",
      "hub.win": "下载 Windows 测试版",
      "hub.setup": "解压 ZIP 后运行 flash.bat。需要 Python 3.8+ 和 Tk。",
      "hub.stop": "请先检查硬件版本。无法读取或编号不符时请停止。",
      "page.title": "Star03 HUB：网页刷写器",
      "top.download": "选择下载平台",
      "top.language": "语言",
      "download.soon": "即将推出",
      "download.native": "原生刷写器",
      "download.nativeMeta": "所有版本",
      "empty.title": "平板未连接",
      "empty.body": "XP-Pen Star 03 v2 / UGEE M708 V2。浏览器将请求 HID 访问权限。",
      "empty.dfuTitle": "正在等待引导程序",
      "empty.dfuBody": "平板正在切换到 28BD:1227。",
      "unsupported.title.browser": "浏览器不受支持",
      "unsupported.title.https": "需要 HTTPS",
      "unsupported.body.browser": "WebHID 和 WebUSB 不可用。请使用 Chrome 或 Edge 打开页面。",
      "unsupported.body.https": "WebHID 和 WebUSB 仅在 HTTPS 或 localhost 下可用。请打开安全地址。",
      "connecting.title": "正在等待设备…",
      "connecting.body": "请在 Chrome 弹窗中选择平板。如果列表中没有，请关闭 OpenTabletDriver 或 XP-Pen 驱动，然后重新连接 USB。",
      "runtime.title": "固件更新",
      "runtime.body": "切换至引导模式以更换固件。",
      "dfu.title": "可以刷写",
      "dfu.body": "写入前有 3 秒倒计时。",
      "flashing.title": "正在更新",
      "flashing.body": "请勿断开平板或关闭此标签页。",
      "done.title": "更新完成",
      "done.body": "平板将自动重新连接。如需回滚，请选择 v10 或 stock。",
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
      "success.close": "关闭通知",
      "info.profile": "配置文件",
      "device.bootloaderName": "XP-Pen 引导程序",
      "inner.title": "恢复",
      "inner.body": "通过引导程序完成中断的更新。",
      "inner.button": "继续更新",
      "runtime.enter": "进入引导模式",
      "runtime.connect": "已在 DFU 模式",
      "runtime.hint": "切换后，请在 Chrome 中选择 28BD:1227。",
      "runtime.winNote": "Windows 上 WebUSB 无法将此 HID 平板切换到 DFU。请下载原生刷写器：flash.bat 会自动进入 DFU 并完成刷写。",
      "runtime.winDownload": "下载 Windows 刷写器",
      "flash.profileLabel": "固件配置文件",
      "flash.update": "更新固件",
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
      "connect.device": "连接设备",
      "connect.bootloader": "连接引导程序",
      "connect.again": "重新连接",
      "connect.webhidUnavailable": "连接设备",
      "connect.openHttps": "连接设备",
      "tag.recommended": "推荐",
      "tag.experimental": "实验性",
      "donate.label": "支持项目",
      "donate.soon": "捐赠链接即将推出",
      "guide.button": "连接指南",
      "guide.title": "连接指南",
      "guide.sub": "需要 Chrome/Edge 和 HTTPS。如果浏览器找不到平板，请关闭 OpenTabletDriver 或 XP-Pen 驱动。",
      "guide.windows": "Windows",
      "guide.linux": "Linux",
      "guide.win1": "安装 Python 3.8+（勾选“Add Python to PATH”），下载 Windows 压缩包并解压。",
      "guide.win2": "将笔移开 5 厘米，运行 flash.bat 并点击 Check tablet。",
      "guide.win3": "选择 p8 以使用带压感的原始输入。移开笔后再确认。",
      "guide.win4": "请先检查硬件版本。无法读取或编号不符时请停止。",
      "guide.win5": "Windows 上无法通过 WebUSB 进入 DFU。手动运行 xppen-tools.exe dfu --runtime-pid 0907 后，仍可点击本页的“已在 DFU 中”。",
      "guide.linux1": "在 Chrome 或 Chromium 中通过 HTTPS 打开网站。",
      "guide.linux2": "执行下面的命令一次。它会为当前用户开放数位板和引导程序访问权限。",
      "guide.linux3": "重新插拔平板并刷新页面。",
      "guide.linux4": "刷写时请停止 OpenTabletDriver，完成后再启动。",
      "guide.copy": "复制命令",
      "guide.copied": "已复制",
      "guide.copyManual": "按 Ctrl+C 复制",
      "guide.linuxNote": "规则写入 /etc/udev/rules.d/70-star03-browser.rules。如果已有 70-wacom-browser.rules，可以把这些行追加进去。",
      "guide.macos": "macOS：暂不支持此平板的 WebHID/WebUSB。原生 macOS 版本可用后请使用原生刷写器。",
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
      "modal.winMeta": "ZIP, Python 3.8+",
      "modal.linuxMeta": "tar.gz, Python 3.8+",
      "modal.macMeta": "tar.gz, Python 3.8+",
      "modal.universal": "通用",
      "modal.allMeta": "ZIP，所有平台",
      "modal.browserNote": "<strong>网页刷写器：</strong>需要 Chrome/Edge 和 HTTPS 或 localhost。系统必须允许 WebUSB 访问 HID 设备。",
      "modal.manualNote": "<strong>手动 DFU：</strong>将平板切换到引导模式（28BD:1227）后刷新页面。如果未能自动连接，请使用主界面的“恢复”区块。",
      "toast.webhidUnavailable": "WebHID 不可用。",
      "toast.usbUnavailable": "WebUSB 不可用。请使用原生刷写器。",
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
      "toast.bootloaderRequested": "未找到引导程序。Windows 上请运行 xppen-tools.exe dfu --runtime-pid 0907，然后点击“已在 DFU 中”。",
      "toast.updateFailed": "更新失败。",
      "toast.unexpectedPid": "意外的产品 ID：0x{pid}。",
      "error.couldNotEnterDfu": "无法进入 DFU：{message}",
      "error.wrongInterface": "此 HID 接口没有 64 字节输出报告。请重新连接并选择 vendor 接口，而不是笔或快捷键接口。",
      "error.webusbOpen": "Chrome 无法通过 USB 打开平板（{message}）。此 HID 设备的 WebUSB 被阻止，请使用原生刷写器进入 DFU。",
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

  const FALLBACK_PROFILES = [
    { key: "p8", title: "p8 / 998 Hz RAW + Pressure", desc: "998.2 Hz, 0 drops >5 ms, pressure 1/128, no smoothing.", file: "p8.b64", crc: 0x00ec, crc_hex: "0x00EC" },
    { key: "p9", title: "p9 / 1000 Hz Pure-OSU", desc: "1000.2 Hz, 0 drops >5 ms, pressure on demand, RAW.", file: "p9.b64", crc: 0xb860, crc_hex: "0xB860" },
    { key: "p12", title: "p12 / Light Smoothing (experimental)", desc: "EMA alpha=32, 988 Hz, frame-to-frame jitter 0.012 mm.", file: "p12.b64", crc: 0x67b2, crc_hex: "0x67B2" },
    { key: "v10", title: "v10 / Safe rollback", desc: "Proven 380 Hz baseline, 0 drops.", file: "v10.b64", crc: 0xd6ff, crc_hex: "0xD6FF" },
    { key: "stock", title: "stock / Factory firmware", desc: "Factory UG901_BPU1006_V11, ~266 Hz.", file: "stock.b64", crc: 0xd265, crc_hex: "0xD265" },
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
    nativeBtn: $("#nativeBtn"),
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
    toast: $("#toast"),
  };

  const state = {
    mode: "empty", // empty | connecting | runtime | dfu | flashing | done | error
    device: null,
    transport: null,
    profiles: FALLBACK_PROFILES,
    selected: "p8",
    busy: false,
    lastError: "",
    expectDisconnect: false,
    awaitingDfu: false,
    userDisconnected: false,
    fwCache: new Map(),
    firmwareLabel: null,
    successInfo: null,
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
    const raw = profile.title || profile.key || "";
    const match = raw.match(/^([^—–/]+?)\s*(?:—|–|\/)\s*(.+)$/);
    if (match) return { key: match[1].trim(), name: match[2].trim() };
    return { key: profile.key || "", name: raw };
  }

  function renderProfiles() {
    if (!ui.profileGrid) return;
    ui.profileGrid.innerHTML = "";
    for (const p of state.profiles) {
      const parts = profileDisplay(p);
      const btn = document.createElement("button");
      btn.type = "button";
      btn.className = "profile-card" + (p.key === state.selected ? " selected" : "");
      btn.dataset.key = p.key;
      btn.disabled = state.busy || state.mode === "flashing";
      btn.setAttribute("aria-pressed", p.key === state.selected ? "true" : "false");
      btn.innerHTML = `
        <span class="profile-top">
          <span class="profile-key">${parts.key}</span>
          <span class="profile-title">${parts.name}</span>
          ${p.key === "p8" ? `<span class="tag tag-mint">${t("tag.recommended")}</span>` : ["g6speed","p12"].includes(p.key) ? `<span class="tag tag-amber">${t("tag.experimental")}</span>` : ""}
        </span>
        <span class="profile-meta">CRC ${p.crc_hex || "n/a"}</span>
      `;
      btn.addEventListener("click", () => {
        if (state.busy || state.mode === "flashing") return;
        state.selected = p.key;
        renderProfiles();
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
    if (ui.infoName) ui.infoName.textContent = "XP-Pen Star 03 v2";
    if (ui.infoUsb) ui.infoUsb.textContent = `${vid}:${pid}`;
    if (ui.infoMode) {
      if (dev.productId === DFU_PID) ui.infoMode.textContent = t("info.dfu");
      else if (dev.productId === RUNTIME_PID) ui.infoMode.textContent = state.firmwareLabel || t("info.unknown");
      else ui.infoMode.textContent = "n/a";
    }
    const active = selectedProfile();
    if (ui.infoProfile) {
      ui.infoProfile.textContent = active ? profileDisplay(active).name : "n/a";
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
      ui.successText.textContent = t(
        info.ready ? "success.body.ready" : "success.body.reconnecting",
        { profile: info.profile, crc: info.crc }
      );
    }
    if (ui.successClose) ui.successClose.setAttribute("aria-label", t("success.close"));
  }

  function render() {
    if (!ui.card) return;
    ui.card.dataset.mode = state.mode;
    document.getElementById("winStart").hidden = !IS_WINDOWS || state.busy ||
      !["empty", "unsupported", "error"].includes(state.mode);
    const connected = state.mode === "runtime" || state.mode === "dfu" || state.mode === "flashing";
    const browserReady = hidSupported && window.isSecureContext;
    const showFlash = state.mode === "dfu" || state.mode === "flashing" || (state.mode === "error" && state.transport);

    if (ui.inner) ui.inner.hidden = !browserReady || (state.mode !== "empty" && state.mode !== "connecting");
    if (ui.info) ui.info.hidden = false;
    if (ui.runtime) ui.runtime.hidden = state.mode !== "runtime";
    if (ui.enterDfuBtn) ui.enterDfuBtn.hidden = IS_WINDOWS;
    if (ui.runtimeHint) ui.runtimeHint.hidden = IS_WINDOWS;
    if (ui.runtimeWindows) ui.runtimeWindows.hidden = !IS_WINDOWS;
    if (ui.flashPanel) ui.flashPanel.hidden = !showFlash;
    if (ui.connectBtn) {
      ui.connectBtn.hidden = connected;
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
    if (ui.flashBtn) {
      const canFlash = state.mode === "dfu" || (state.mode === "error" && !!state.transport);
      ui.flashBtn.disabled = state.busy || !canFlash;
    }
    if (ui.disconnectBtn) ui.disconnectBtn.disabled = state.busy || state.mode === "flashing";
    if (ui.enterDfuBtn) ui.enterDfuBtn.disabled = state.busy;
    if (ui.connectDfuBtn) ui.connectDfuBtn.disabled = state.busy;
    if (ui.dfuBtn) ui.dfuBtn.disabled = state.busy || !browserReady;
    renderProfiles();
    setInfo();

    switch (state.mode) {
      case "empty":
        if (!hidSupported) {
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
        ui.text.textContent = t("runtime.body");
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
        this.pending = null;
        clearTimeout(p.timer);
        p.resolve(payload);
        return;
      }
      logLine(`RX cmd ${cmd}: ${hex(payload)}`);
    }
    async sendFrame(frame) {
      for (let off = 0; off < frame.length; off += REPORT_SIZE) {
        const chunk = new Uint8Array(REPORT_SIZE);
        chunk.set(frame.subarray(off, off + REPORT_SIZE));
        await this.device.sendReport(0, chunk);
        await sleep(1);
      }
    }
    transact(cmd, payload, timeout = 6000) {
      if (this.pending) return Promise.reject(new Error(t("error.transactionPending")));
      const body = new Uint8Array(1 + payload.length);
      body[0] = cmd;
      body.set(payload, 1);
      const frame = encodeFrame(body);
      return new Promise((resolve, reject) => {
        const timer = setTimeout(() => {
          this.pending = null;
          reject(new Error(t("error.timeout", { cmd })));
        }, timeout);
        this.pending = { cmd, resolve, reject, timer };
        this.sendFrame(frame).catch((err) => {
          clearTimeout(timer);
          this.pending = null;
          reject(err);
        });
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
  }

  async function checkChip(transport) {
    // READ_CRC of each single byte uniquely identifies the expected value.
    const id = [0x53, 0x20, 0xa0, 0x26];
    for (let i=0; i<id.length; i++) {
      const query = new Uint8Array(8);
      writeU32LE(query, 0, 0xbf80f220 + i);
      writeU32LE(query, 4, 1);
      const r = await transport.transact(4, query, 6000);
      if (r.length < 2 || (r[0] | (r[1]<<8)) !== crc16([id[i]]))
        throw new Error(t("hub.stop"));
    }
    logLine("DEVID 0x26A02053 · PIC32MX230F128H");
  }

  function packRecords(records, maxBytes = CHUNK) {
    const chunks = [];
    let current = [];
    let size = 0;
    for (const rec of records) {
      if (size + rec.length > maxBytes && current.length) {
        chunks.push(concatBytes(current, size));
        current = [];
        size = 0;
      }
      current.push(rec);
      size += rec.length;
    }
    if (current.length) chunks.push(concatBytes(current, size));
    return chunks;
  }

  function concatBytes(parts, total) {
    const out = new Uint8Array(total);
    let off = 0;
    for (const p of parts) {
      out.set(p, off);
      off += p.length;
    }
    return out;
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
    if (device.productId !== DFU_PID) return false;
    return (device.collections || []).some((collection) =>
      (collection.outputReports || []).some((report) => reportBytes(report) >= 64)
    );
  }

  async function knownHidDevice(productId = null) {
    if (!navigator.hid.getDevices) return null;
    const devices = await navigator.hid.getDevices();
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
    const devices = await navigator.hid.getDevices();
    if (targetPid === DFU_PID) return devices.find(isDfuInterface) || null;
    if (targetPid === RUNTIME_PID) return devices.find((d) => d.productId === RUNTIME_PID) || null;
    return devices.find((d) => d.productId === RUNTIME_PID) || devices.find(isDfuInterface) || null;
  }

  async function autoConnectKnown({ targetPid = null, timeout = 0, delay = 0 } = {}) {
    if (!hidSupported || state.userDisconnected) return false;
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
    return devices.find((d) => d.productId === productId) || null;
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
      const end = Math.min(data[0], data.length);
      let value = "";
      for (let i = 2; i + 1 < end; i += 2) {
        const code = data[i] | (data[i + 1] << 8);
        if (code >= 0x20 && code !== 0x7f) value += String.fromCharCode(code);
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

  async function openDfuTransport(dev) {
    const outputReports = (dev.collections || []).flatMap((c) => c.outputReports || []);
    if (outputReports.length && !outputReports.some((r) => reportBytes(r) >= 64)) {
      throw new Error(t("error.wrongInterface"));
    }
    state.transport = new HidTransport(dev);
    await state.transport.open();
    state.expectDisconnect = false;
    state.awaitingDfu = false;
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

  async function enterBootloader() {
    if (IS_WINDOWS) {
      toast(t("toast.windowsDfuUnsupported"), true);
      showNativeModal();
      return;
    }
    if (!state.device || state.device.productId !== RUNTIME_PID) return;
    if (!usbSupported) {
      showNativeModal();
      toast(t("toast.usbUnavailable"), true);
      return;
    }
    if (state.busy) return;
    state.userDisconnected = false;
    resetSuccess();
    state.awaitingDfu = false;
    cancelAutoConnect();
    state.busy = true;
    setMode("connecting");
    let usb = null;
    try {
      await closeCurrent();
      usb = await knownUsbDevice(RUNTIME_PID);
      if (!usb) {
        try {
          usb = await navigator.usb.requestDevice({
            filters: [{ vendorId: VENDOR_ID, productId: RUNTIME_PID }],
          });
        } catch (err) {
          if (err && err.name === "NotFoundError") {
            setMode("empty");
            toast(t("toast.noTablet"));
            return;
          }
          throw err;
        }
      }
      if (!usb) {
        setMode("empty");
        return;
      }
      try {
        await usb.open();
      } catch (err) {
        throw new Error(t("error.webusbOpen", { message: err.message || err }));
      }
      try {
        await usb.selectConfiguration(1);
      } catch (_) {
        // Some platforms already select the only configuration.
      }

      // The magic string-descriptor request reboots the tablet into its
      // resident DFU bootloader. It normally never completes: the device
      // detaches from the bus while the control transfer is in flight.
      const transfer = usb
        .controlTransferIn(
          {
            requestType: "standard",
            recipient: "device",
            request: 6,
            value: 0x03c8,
            index: 0x0409,
          },
          12
        )
        .catch(() => null);
      await Promise.race([transfer, sleep(4000)]);
      try {
        await usb.close();
      } catch (_) {}

      // Wait for the bootloader to finish re-enumerating as 28BD:1227.
      await sleep(1200);
      state.awaitingDfu = true;
      state.lastError = "";
      setMode("empty");
    } catch (err) {
      const message = err.message || String(err);
      setMode("error", t("error.couldNotEnterDfu", { message }));
      toast(t("toast.updateFailed"), true);
      showNativeModal();
    } finally {
      if (usb) {
        try {
          await usb.close();
        } catch (_) {}
      }
      state.busy = false;
      render();
      if (state.awaitingDfu) {
        autoConnectKnown({ targetPid: DFU_PID, timeout: 7000, delay: 200 }).then((attached) => {
          if (!attached && state.awaitingDfu) toast(t("toast.bootloaderRequested"));
        });
      }
    }
  }

  // ---------------------------------------------------------------------------
  // Flashing
  // ---------------------------------------------------------------------------

  let flashWarningTimer = null;
  let flashWarningCancelHandler = null;

  function showFlashWarning() {
    return new Promise((resolve) => {
      if (!ui.flashWarning) {
        resolve(true);
        return;
      }
      const duration = 3000;
      const started = performance.now();
      let lastSecond = 4;
      let done = false;
      const app = document.querySelector(".app");

      if (flashWarningTimer) {
        clearInterval(flashWarningTimer);
        flashWarningTimer = null;
      }
      if (flashWarningCancelHandler && ui.flashWarningCancel) {
        ui.flashWarningCancel.removeEventListener("click", flashWarningCancelHandler);
      }

      const finish = (start) => {
        if (done) return;
        done = true;
        if (flashWarningTimer) {
          clearInterval(flashWarningTimer);
          flashWarningTimer = null;
        }
        if (flashWarningCancelHandler && ui.flashWarningCancel) {
          ui.flashWarningCancel.removeEventListener("click", flashWarningCancelHandler);
          flashWarningCancelHandler = null;
        }
        ui.flashWarning.hidden = true;
        if (app) app.removeAttribute("inert");
        resolve(start);
      };

      flashWarningCancelHandler = () => finish(false);
      ui.flashWarningCancel?.addEventListener("click", flashWarningCancelHandler);

      ui.flashWarning.hidden = false;
      if (ui.flashWarningBar) ui.flashWarningBar.style.transform = "scaleX(1)";
      if (ui.flashWarningCount) ui.flashWarningCount.textContent = t("warning.countdown", { n: 3 });
      if (app) app.setAttribute("inert", "");
      try {
        ui.flashWarning.focus({ preventScroll: true });
      } catch (_) {}

      flashWarningTimer = setInterval(() => {
        const remaining = Math.max(0, duration - (performance.now() - started));
        if (ui.flashWarningBar) {
          ui.flashWarningBar.style.transform = `scaleX(${remaining / duration})`;
        }
        const seconds = Math.max(1, Math.ceil(remaining / 1000));
        if (seconds !== lastSecond) {
          lastSecond = seconds;
          if (ui.flashWarningCount) {
            ui.flashWarningCount.textContent = t("warning.countdown", { n: seconds });
          }
        }
        if (remaining <= 0) finish(true);
      }, 50);
    });
  }

  async function flashSelected() {
    if (state.busy) return;
    if ((state.mode !== "dfu" && state.mode !== "error") || !state.transport) return;
    state.busy = true;
    render();
    const proceed = await showFlashWarning();
    state.busy = false;
    render();
    if (!proceed) {
      toast(t("toast.flashCanceled"));
      return;
    }
    if ((state.mode === "dfu" || state.mode === "error") && state.transport) {
      await startFlash();
    }
  }

  async function startFlash() {
    if ((state.mode !== "dfu" && state.mode !== "error") || !state.transport) return;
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
      const chunks = packRecords(hexRecords);
      logLine(t("log.loaded", { bytes: records.length, records: hexRecords.length, frames: chunks.length }));

      logLine(t("log.readStatus"));
      const boot = await state.transport.transact(0x01, new Uint8Array(0), 6000);
      logLine(t("log.bootStatus", { value: hex(boot) }));

      await checkChip(state.transport);
      logLine(t("log.erase"));
      await state.transport.transact(0x02, new Uint8Array(0), 15000);
      logLine(t("log.eraseOk"));

      const total = chunks.length;
      logLine(t("log.programming", { total }));
      for (let n = 1; n <= total; n++) {
        const chunk = chunks[n - 1];
        await state.transport.transact(0x03, chunk, 15000);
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
      logLine(t("log.deviceCrc", { got: gotHex, expected: profile.crc_hex }));
      if (got !== profile.crc) {
        throw new Error(t("error.crcMismatch", { expected: profile.crc_hex, got: gotHex }));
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
        profile: profileDisplay(profile).name,
        crc: profile.crc_hex || "n/a",
        ready: false,
      };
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
    } catch (err) {
      const message = err.message || String(err);
      logLine(t("log.error", { message }));
      setFlashStatus(t("status.stopped"), "err");
      setMode("error", message);
    } finally {
      state.busy = false;
      render();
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
    setGuideTab("win");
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
      const res = await fetch("firmware/manifest.json");
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      const manifest = await res.json();
      if (manifest.profiles && manifest.profiles.length) {
        state.profiles = manifest.profiles;
      }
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

    ui.connectBtn?.addEventListener("click", connectDevice);
    ui.dfuBtn?.addEventListener("click", connectDfu);
    ui.enterDfuBtn?.addEventListener("click", enterBootloader);
    ui.connectDfuBtn?.addEventListener("click", connectDfu);
    ui.flashBtn?.addEventListener("click", flashSelected);
    ui.disconnectBtn?.addEventListener("click", disconnectClicked);
    ui.successClose?.addEventListener("click", dismissSuccess);
    ui.successBanner?.addEventListener("animationend", (event) => {
      if (event.animationName === "success-out") finishSuccessDismiss();
    });
    ui.nativeBtn?.addEventListener("click", () => {
      closeDownloadMenu();
      showNativeModal();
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
    autoConnectKnown({ timeout: 3000, delay: 250 });
  }

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", init);
  } else {
    init();
  }
})();
