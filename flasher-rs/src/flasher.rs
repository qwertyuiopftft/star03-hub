use sha2::{Digest, Sha256};
use std::fs;
use std::io::{BufRead, BufReader, Write};
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::Arc;
use std::thread;
use std::time::{Duration, Instant};

pub const APP: &str = "Star03 OSU CFW Flasher";
pub const VERSION: &str = "0.4.0";
pub const TARGET_DEVID: u32 = 0x26A02053;
pub const TARGET_MCU: &str = "PIC32MX230F128H rev A2";
pub const TARGET_FW_PREFIX: &str = "UG901_BPU1006";
pub const RUNTIME_PID: &str = "0907";
pub const BOOT_PID: &str = "1227";
pub const USB_ID: &str = "28BD";

#[cfg(target_os = "linux")]
static XPPEN_TOOL: &[u8] = include_bytes!("../assets/bin/xppen-tools-linux");
#[cfg(target_os = "windows")]
static XPPEN_TOOL: &[u8] = include_bytes!("../assets/bin/xppen-tools-windows.exe");
#[cfg(target_os = "macos")]
static XPPEN_TOOL: &[u8] = include_bytes!("../assets/bin/xppen-tools-macos");

const P1_BYTES: &[u8] = include_bytes!("../assets/firmware/p1.hex");
const P5_BYTES: &[u8] = include_bytes!("../assets/firmware/p5.hex");
const V10_BYTES: &[u8] = include_bytes!("../assets/firmware/v10.hex");
const STOCK_BYTES: &[u8] = include_bytes!("../assets/firmware/stock.hex");

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum DeviceState {
    Runtime,
    Dfu,
    Absent,
}

impl DeviceState {
    pub fn label(self) -> &'static str {
        match self {
            DeviceState::Runtime => "Runtime (28BD:0907)",
            DeviceState::Dfu => "DFU bootloader (28BD:1227)",
            DeviceState::Absent => "Not connected",
        }
    }
}

#[derive(Clone, Debug)]
pub struct DeviceInfo {
    pub state: DeviceState,
    pub raw: String,
    pub firmware: Option<String>,
    pub width: Option<u32>,
    pub height: Option<u32>,
    pub ep82_interval: Option<u32>,
}

#[derive(Clone, Copy)]
pub struct Profile {
    pub key: &'static str,
    pub title: &'static str,
    pub description: &'static str,
    pub otd: &'static str,
    pub crc: &'static str,
    pub sha256: &'static str,
    pub hex: &'static [u8],
    pub recommended: bool,
}

pub const PROFILES: &[Profile] = &[
    Profile {
        key: "p1",
        title: "p1 — 995 Hz RAW (recommended)",
        description: "1000 Hz, coil=24, precharge=16 us, ADCS=4, n=6, pos1, Pure-OSU. The profile that measured 995.3 Hz on an active spinner.",
        otd: "OTD: Antichatter 3.5/1.5 (smooth) or RadialFollow 8/15. OTD RAW also works.",
        crc: "0x802D",
        sha256: "a1e7bcc577a8d8b845d028fd6ed0bd24e2666b7d339c6d65537da6eb23233e62",
        hex: P1_BYTES,
        recommended: true,
    },
    Profile {
        key: "p5",
        title: "p5 — experimental SMOOTH",
        description: "1000 Hz with the stock avg interpolation plus the built-in RadialHyper filter. Use OTD RAW. Test before sharing.",
        otd: "OTD: RAW (no filters) — the firmware already filters.",
        crc: "0xE4B6",
        sha256: "e5369b37a643f5e68c18a2891ee7e2e31b426cfe7b8d52628a29adecc7682952",
        hex: P5_BYTES,
        recommended: false,
    },
    Profile {
        key: "v10",
        title: "v10 — safe rollback (380 Hz)",
        description: "Proven baseline, 380 Hz, 0 drops. Use this if a new profile feels wrong.",
        otd: "OTD: restore the settings you used before.",
        crc: "—",
        sha256: "03fd4a9d9394c6e2f6a87d707ffe684fa7a7f07f6254459bb16c9782208adcd6",
        hex: V10_BYTES,
        recommended: false,
    },
    Profile {
        key: "stock",
        title: "stock — factory firmware",
        description: "Factory UG901_BPU1006_V11, ~266 Hz. Full recovery/rollback image.",
        otd: "OTD: restore the settings you used before.",
        crc: "—",
        sha256: "bf9f719ce3fec30a2fb2917e21a94f55271ddeb4c4db26f16ee6fdad1d122e9e",
        hex: STOCK_BYTES,
        recommended: false,
    },
];

impl Profile {
    pub fn verify(&self) -> Result<(), String> {
        if self.hex.len() != 281_644 {
            return Err(format!(
                "{}: unexpected image size {} (expected 281644)",
                self.key,
                self.hex.len()
            ));
        }
        let digest = Sha256::digest(self.hex);
        let actual = digest.iter().map(|b| format!("{b:02x}")).collect::<String>();
        if actual != self.sha256 {
            return Err(format!(
                "{}: SHA256 mismatch!\n  expected {}\n  actual   {}",
                self.key, self.sha256, actual
            ));
        }
        Ok(())
    }
}

pub fn profile(key: &str) -> Option<&'static Profile> {
    PROFILES.iter().find(|p| p.key == key)
}

#[derive(Clone)]
pub struct Flasher {
    tool: PathBuf,
    work_dir: PathBuf,
}

impl Flasher {
    pub fn new() -> Result<Self, String> {
        let base = std::env::temp_dir().join(format!("star03-flasher-{}", std::process::id()));
        fs::create_dir_all(&base).map_err(|e| format!("cannot create temp dir: {e}"))?;
        let name = if cfg!(target_os = "windows") {
            "xppen-tools.exe"
        } else {
            "xppen-tools"
        };
        let tool = base.join(name);
        fs::write(&tool, XPPEN_TOOL).map_err(|e| format!("cannot extract xppen-tools: {e}"))?;
        #[cfg(unix)]
        {
            use std::os::unix::fs::PermissionsExt;
            let mut perms = fs::metadata(&tool)
                .map_err(|e| format!("cannot stat xppen-tools: {e}"))?
                .permissions();
            perms.set_mode(0o755);
            fs::set_permissions(&tool, perms)
                .map_err(|e| format!("cannot chmod xppen-tools: {e}"))?;
        }
        Ok(Self { tool, work_dir: base })
    }

    pub fn tool_path(&self) -> &Path {
        &self.tool
    }

    fn run(&self, args: &[&str], input: Option<&str>) -> Result<(String, i32), String> {
        let mut cmd = Command::new(&self.tool);
        cmd.args(args);
        cmd.stdin(if input.is_some() {
            Stdio::piped()
        } else {
            Stdio::null()
        });
        cmd.stdout(Stdio::piped());
        cmd.stderr(Stdio::piped());
        let mut child = cmd
            .spawn()
            .map_err(|e| format!("cannot start xppen-tools: {e}"))?;
        if let Some(text) = input {
            if let Some(stdin) = child.stdin.as_mut() {
                stdin
                    .write_all(text.as_bytes())
                    .map_err(|e| format!("cannot write to xppen-tools: {e}"))?;
            }
        }
        let out = child
            .wait_with_output()
            .map_err(|e| format!("xppen-tools failed: {e}"))?;
        let mut text = String::from_utf8_lossy(&out.stdout).to_string();
        text.push_str(&String::from_utf8_lossy(&out.stderr));
        Ok((text, out.status.code().unwrap_or(-1)))
    }

    pub fn info_raw(&self) -> Result<String, String> {
        Ok(self.run(&["info"], None)?.0)
    }

    pub fn state(&self) -> Result<(DeviceState, String), String> {
        let out = self.info_raw()?;
        let low = out.to_lowercase();
        let state = if low.contains("28bd:1227")
            || low.contains("bootloader:")
            || low.contains("boot state:")
        {
            DeviceState::Dfu
        } else if low.contains("28bd:0907") || low.contains("runtime device:") {
            DeviceState::Runtime
        } else {
            DeviceState::Absent
        };
        Ok((state, out))
    }

    pub fn device_info(&self) -> Result<DeviceInfo, String> {
        let (state, raw) = self.state()?;
        let firmware = raw
            .lines()
            .find_map(|l| l.trim().strip_prefix("[INFO] Firmware:").map(|s| s.trim().to_string()));
        let mut width = None;
        let mut height = None;
        for line in raw.lines() {
            if let Some(rest) = line.trim().strip_prefix("[INFO] Tablet:") {
                let rest = rest.trim();
                if let Some((w, tail)) = rest.split_once('x') {
                    width = w.trim().parse::<u32>().ok();
                    height = tail
                        .split(|c: char| !c.is_ascii_digit())
                        .next()
                        .and_then(|h| h.parse::<u32>().ok());
                }
            }
        }
        let ep82_interval = raw.lines().find_map(|l| {
            if l.contains("EP82 IN:") {
                l.split("bInterval=")
                    .nth(1)
                    .and_then(|s| s.split(|c: char| !c.is_ascii_digit()).next())
                    .and_then(|s| s.parse::<u32>().ok())
            } else {
                None
            }
        });
        Ok(DeviceInfo {
            state,
            raw,
            firmware,
            width,
            height,
            ep82_interval,
        })
    }

    pub fn wait_for_state(&self, wanted: DeviceState, timeout: Duration) -> bool {
        let deadline = Instant::now() + timeout;
        while Instant::now() < deadline {
            if let Ok((state, _)) = self.state() {
                if state == wanted {
                    return true;
                }
            }
            thread::sleep(Duration::from_millis(500));
        }
        false
    }

    /// Read the PIC32 DEVID via the bootloader's own boot-info header.
    /// xppen-tools prints it before the slow 128 KiB dump starts.
    pub fn read_devid(&self, log: &mut dyn FnMut(String)) -> Result<Option<u32>, String> {
        let (state, _) = self.state()?;
        if state == DeviceState::Absent {
            return Err("Tablet not connected (28BD:0907 / 28BD:1227 not found).".into());
        }
        if state == DeviceState::Runtime {
            log("Entering DFU for a read-only revision check...".into());
            let (out, _) = self.run(&["dfu", "--runtime-pid", RUNTIME_PID], None)?;
            if !out.trim().is_empty() {
                log(out);
            }
            if !self.wait_for_state(DeviceState::Dfu, Duration::from_secs(12)) {
                return Err("Tablet did not enter DFU mode.".into());
            }
        }

        let tmp = self.work_dir.join("revcheck");
        let _ = fs::remove_dir_all(&tmp);
        fs::create_dir_all(&tmp).map_err(|e| format!("cannot create temp dir: {e}"))?;
        let tmp_s = tmp.to_string_lossy().to_string();

        let mut child = Command::new(&self.tool)
            .args(["dump", &tmp_s, "--pid", BOOT_PID, "--force"])
            .stdout(Stdio::piped())
            .stderr(Stdio::null())
            .spawn()
            .map_err(|e| format!("cannot start DEVID read: {e}"))?;

        let mut devid = None;
        if let Some(stdout) = child.stdout.take() {
            let reader = BufReader::new(stdout);
            for line in reader.lines().flatten() {
                log(line.clone());
                if let Some(v) = parse_devid_line(&line) {
                    devid = Some(v);
                    break;
                }
            }
        }
        let _ = child.kill();
        let _ = child.wait();
        let _ = fs::remove_dir_all(&tmp);

        // Return to runtime if the killed dump left us in DFU.
        for _ in 0..24 {
            match self.state().map(|(s, _)| s) {
                Ok(DeviceState::Runtime) => break,
                Ok(DeviceState::Dfu) => {
                    let _ = self.run(&["exit-dfu", "--pid", BOOT_PID], None);
                }
                _ => {}
            }
            thread::sleep(Duration::from_millis(500));
        }
        Ok(devid)
    }

    pub fn check_device(
        &self,
        force: bool,
        log: &mut dyn FnMut(String),
    ) -> Result<(DeviceInfo, Option<u32>), String> {
        let info = self.device_info()?;
        if info.state == DeviceState::Absent {
            return Err(
                "Tablet not found.\n\
                 * Connect it directly by USB.\n\
                 * Close OpenTabletDriver / XP-Pen driver if it holds the device.\n\
                 * Expected: 28BD:0907 (runtime) or 28BD:1227 (DFU)."
                    .into(),
            );
        }
        log(format!("Detected: {}", info.state.label()));
        if let Some(fw) = &info.firmware {
            log(format!("Firmware: {fw}"));
            if !fw.contains(TARGET_FW_PREFIX) && !force {
                return Err(format!(
                    "Unexpected firmware string: {fw}\nExpected a {TARGET_FW_PREFIX}_* build.\nUse --force only if you are sure."
                ));
            }
        }
        if let Some(w) = info.width {
            if w != 50794 || info.height != Some(30474) {
                log(format!(
                    "Warning: unusual active area {}x{:?} (expected 50794x30474)",
                    w, info.height
                ));
            }
        }

        let mut devid = None;
        log("Reading MCU DEVID (read-only)...".into());
        match self.read_devid(log) {
            Ok(v) => {
                devid = v;
                if let Some(id) = v {
                    log(format!("PIC32 DEVID: 0x{id:08X}"));
                    if id != TARGET_DEVID && !force {
                        return Err(format!(
                            "Unsupported hardware revision: DEVID 0x{id:08X}.\n\
                             This firmware targets 0x{TARGET_DEVID:08X} ({TARGET_MCU}).\n\
                             Refusing to flash. Use --force only after independent verification."
                        ));
                    }
                } else {
                    log("Warning: DEVID line not found in bootloader output.".into());
                }
            }
            Err(e) => {
                log(format!("DEVID read failed: {e}"));
                if !force {
                    return Err(format!(
                        "{e}\nRevision check failed. Use --force only at your own risk."
                    ));
                }
            }
        }

        let info = self.device_info()?;
        Ok((info, devid))
    }

    fn write_profile(&self, profile: &Profile) -> Result<PathBuf, String> {
        profile.verify()?;
        let path = self.work_dir.join(format!("{}.hex", profile.key));
        fs::write(&path, profile.hex).map_err(|e| format!("cannot write firmware: {e}"))?;
        Ok(path)
    }

    pub fn flash(
        &self,
        profile: &Profile,
        force: bool,
        log: &mut dyn FnMut(String),
    ) -> Result<(), String> {
        let hex = self.write_profile(profile)?;
        log(format!(
            "Profile {} — {} ({})",
            profile.key, profile.title, profile.crc
        ));
        log("Checking tablet and hardware revision...".into());
        let (info, devid) = self.check_device(force, log)?;
        if let Some(id) = devid {
            log(format!("DEVID 0x{id:08X} OK."));
        }
        log(format!("Device: {}", info.state.label()));

        let otd_was_running = stop_otd_linux(log);
        if !otd_was_running && cfg!(not(target_os = "linux")) {
            log("Note: close OpenTabletDriver / XP-Pen driver if it holds the tablet.".into());
        }

        let result = (|| -> Result<(), String> {
            let (state, _) = self.state()?;
            if state == DeviceState::Runtime {
                log("Entering DFU bootloader...".into());
                let (out, _) = self.run(&["dfu", "--runtime-pid", RUNTIME_PID], None)?;
                if !out.trim().is_empty() {
                    log(out);
                }
                if !self.wait_for_state(DeviceState::Dfu, Duration::from_secs(15)) {
                    return Err("Tablet did not enter DFU mode.".into());
                }
            } else if state != DeviceState::Dfu {
                return Err("Tablet disappeared before flashing.".into());
            }

            log("Writing firmware...".into());
            let hex_s = hex.to_string_lossy().to_string();
            let (out, _) = self.run(
                &["update", &hex_s],
                Some(&format!("UPDATE {}:{}\n", USB_ID, BOOT_PID)),
            )?;
            log(out.clone());
            if !out.contains("Firmware CRC verified") {
                return Err(
                    "Could not confirm 'Firmware CRC verified'.\n\
                     Do NOT unplug the tablet. Rerun the flasher or use xppen-tools update manually."
                        .into(),
                );
            }

            log("Waiting for reboot and ADC baseline calibration...".into());
            thread::sleep(Duration::from_secs(3));
            if !self.wait_for_state(DeviceState::Runtime, Duration::from_secs(15)) {
                log("Still in DFU; sending exit-dfu...".into());
                let _ = self.run(&["exit-dfu", "--pid", BOOT_PID], None);
                if !self.wait_for_state(DeviceState::Runtime, Duration::from_secs(15)) {
                    return Err("Tablet is still in DFU. Do not unplug; retry the flash.".into());
                }
            }
            Ok(())
        })();

        if otd_was_running {
            start_otd_linux(log);
        }
        result?;
        log(format!("Done. {} flashed successfully.", profile.key));
        log(profile.otd.into());
        Ok(())
    }

    pub fn device_exit_dfu(&self, log: &mut dyn FnMut(String)) -> Result<(), String> {
        let (out, _) = self.run(&["exit-dfu", "--pid", BOOT_PID], None)?;
        if !out.trim().is_empty() {
            log(out);
        }
        if !self.wait_for_state(DeviceState::Runtime, Duration::from_secs(15)) {
            return Err("Tablet did not return to runtime mode.".into());
        }
        Ok(())
    }

    pub fn backup(&self, log: &mut dyn FnMut(String)) -> Result<PathBuf, String> {
        log("Checking tablet...".into());
        self.check_device(false, log)?;
        let otd_was_running = stop_otd_linux(log);

        let result = (|| -> Result<PathBuf, String> {
            let (state, _) = self.state()?;
            if state == DeviceState::Runtime {
                log("Entering DFU...".into());
                let _ = self.run(&["dfu", "--runtime-pid", RUNTIME_PID], None)?;
                if !self.wait_for_state(DeviceState::Dfu, Duration::from_secs(15)) {
                    return Err("Tablet did not enter DFU.".into());
                }
            }
            let stamp = timestamp();
            let outdir = default_backup_dir().join(format!("stock_{stamp}"));
            fs::create_dir_all(&outdir).map_err(|e| format!("cannot create backup dir: {e}"))?;
            log(format!("Backup directory: {}", outdir.display()));
            log("Full dump is slow (~20-40 minutes). Do not unplug USB.".into());
            let outdir_s = outdir.to_string_lossy().to_string();
            let (out, code) = self.run(&["dump", &outdir_s, "--pid", BOOT_PID, "--force"], None)?;
            log(out);
            let _ = self.run(&["exit-dfu", "--pid", BOOT_PID], None);
            self.wait_for_state(DeviceState::Runtime, Duration::from_secs(15));
            if code != 0 {
                return Err(format!("Backup command returned code {code}."));
            }
            Ok(outdir)
        })();

        if otd_was_running {
            start_otd_linux(log);
        }
        result
    }

    pub fn console_check(&self) -> Result<(), String> {
        let info = self.device_info()?;
        println!("State:    {}", info.state.label());
        if let Some(fw) = &info.firmware {
            println!("Firmware: {fw}");
        }
        if let (Some(w), Some(h)) = (info.width, info.height) {
            println!("Area:     {w} x {h}");
        }
        if let Some(e) = info.ep82_interval {
            println!("EP82:     bInterval={e}");
        }
        let mut log = |s: String| println!("{s}");
        match self.read_devid(&mut log)? {
            Some(id) => {
                println!("DEVID:    0x{id:08X}");
                if id == TARGET_DEVID {
                    println!("Hardware: {TARGET_MCU} — OK");
                    Ok(())
                } else {
                    Err(format!(
                        "DEVID mismatch: expected 0x{TARGET_DEVID:08X}, got 0x{id:08X}"
                    ))
                }
            }
            None => Err("DEVID not found".into()),
        }
    }
}

fn parse_devid_line(line: &str) -> Option<u32> {
    let idx = line.find("PIC32MX DEVID:")?;
    let rest = line[idx + "PIC32MX DEVID:".len()..].trim();
    let hex = rest.strip_prefix("0x").or_else(|| rest.strip_prefix("0X"))?;
    u32::from_str_radix(hex.trim(), 16).ok()
}

fn timestamp() -> String {
    // std has no chrono; use SystemTime and format a simple sortable stamp.
    let now = std::time::SystemTime::now()
        .duration_since(std::time::UNIX_EPOCH)
        .unwrap_or_default()
        .as_secs();
    let days = now / 86_400;
    let secs = now % 86_400;
    let (y, m, d) = civil_from_days(days as i64);
    format!(
        "{y:04}{m:02}{d:02}_{:02}{:02}{:02}",
        secs / 3600,
        (secs % 3600) / 60,
        secs % 60
    )
}

fn civil_from_days(z: i64) -> (i64, u32, u32) {
    // Howard Hinnant's civil_from_days.
    let z = z + 719_468;
    let era = if z >= 0 { z } else { z - 146_096 } / 146_097;
    let doe = (z - era * 146_097) as u64;
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146_096) / 365;
    let y = yoe as i64 + era * 400;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let d = (doy - (153 * mp + 2) / 5 + 1) as u32;
    let m = if mp < 10 { mp + 3 } else { mp - 9 } as u32;
    (if m <= 2 { y + 1 } else { y }, m, d)
}

fn default_backup_dir() -> PathBuf {
    std::env::current_exe()
        .ok()
        .and_then(|p| p.parent().map(|p| p.join("backups")))
        .unwrap_or_else(|| std::env::temp_dir().join("star03-backups"))
}

fn run_systemctl(args: &[&str]) -> bool {
    Command::new("systemctl")
        .args(args)
        .stdout(Stdio::null())
        .stderr(Stdio::null())
        .status()
        .map(|s| s.success())
        .unwrap_or(false)
}

fn otd_active_linux() -> bool {
    Command::new("systemctl")
        .args(["--user", "is-active", "opentabletdriver.service"])
        .output()
        .map(|o| String::from_utf8_lossy(&o.stdout).trim() == "active")
        .unwrap_or(false)
}

pub fn stop_otd_linux(log: &mut dyn FnMut(String)) -> bool {
    if !cfg!(target_os = "linux") || !otd_active_linux() {
        return false;
    }
    log("Stopping OpenTabletDriver (to free the USB device)...".into());
    let _ = run_systemctl(&["--user", "stop", "opentabletdriver.service"]);
    thread::sleep(Duration::from_millis(700));
    true
}

pub fn start_otd_linux(log: &mut dyn FnMut(String)) {
    if !cfg!(target_os = "linux") {
        return;
    }
    log("Starting OpenTabletDriver again...".into());
    let _ = run_systemctl(&["--user", "start", "opentabletdriver.service"]);
    thread::sleep(Duration::from_millis(700));
}

/// Tiny cancellation helper for future use (backup/flash can be long).
#[allow(dead_code)]
pub struct Cancel(pub Arc<AtomicBool>);

#[allow(dead_code)]
impl Cancel {
    pub fn new() -> Self {
        Self(Arc::new(AtomicBool::new(false)))
    }
    pub fn cancel(&self) {
        self.0.store(true, Ordering::SeqCst);
    }
    pub fn is_cancelled(&self) -> bool {
        self.0.load(Ordering::SeqCst)
    }
}
