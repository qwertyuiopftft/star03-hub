use crate::flasher::{
    DeviceInfo, DeviceState, Flasher, Profile, APP, PROFILES, TARGET_DEVID, TARGET_FW_PREFIX,
    TARGET_MCU, VERSION,
};
use eframe::egui;
use std::sync::mpsc::{channel, Receiver, TryRecvError};
use std::thread;

enum Msg {
    Log(String),
    Device(DeviceInfo, Option<u32>),
    Done(Result<String, String>),
}

struct Job {
    rx: Receiver<Msg>,
}

pub struct App {
    flasher: Flasher,
    device: Option<DeviceInfo>,
    devid: Option<u32>,
    selected: usize,
    log: Vec<String>,
    job: Option<Job>,
    status: String,
    show_confirm: bool,
    show_backup_confirm: bool,
    pen_away: bool,
    understand: bool,
    backup_note: bool,
}

impl App {
    fn new(flasher: Flasher) -> Self {
        Self {
            flasher,
            device: None,
            devid: None,
            selected: 0,
            log: vec![
                "Star03 OSU CFW Flasher ready.".into(),
                "Click \"Check / Refresh\" to detect the tablet and verify the hardware revision.".into(),
            ],
            job: None,
            status: "Idle".into(),
            show_confirm: false,
            show_backup_confirm: false,
            pen_away: false,
            understand: false,
            backup_note: false,
        }
    }

    fn push_log(&mut self, text: String) {
        for line in text.replace('\r', "\n").lines() {
            let line = line.trim_end();
            if !line.trim().is_empty() {
                self.log.push(line.to_string());
            }
        }
        if self.log.len() > 3000 {
            let drop = self.log.len() - 2500;
            self.log.drain(0..drop);
        }
    }

    fn start_check(&mut self) {
        if self.job.is_some() {
            return;
        }
        let flasher = self.flasher.clone();
        let (tx, rx) = channel();
        self.job = Some(Job { rx });
        self.status = "Checking tablet...".into();
        let tx_log = tx.clone();
        thread::spawn(move || {
            let mut log = |s: String| {
                let _ = tx_log.send(Msg::Log(s));
            };
            match flasher.check_device(false, &mut log) {
                Ok((info, devid)) => {
                    let _ = tx.send(Msg::Device(info, devid));
                    let _ = tx.send(Msg::Done(Ok("Device check complete.".into())));
                }
                Err(e) => {
                    let _ = tx.send(Msg::Done(Err(e)));
                }
            }
        });
    }

    fn start_flash(&mut self, p: &'static Profile) {
        if self.job.is_some() {
            return;
        }
        let flasher = self.flasher.clone();
        let (tx, rx) = channel();
        self.job = Some(Job { rx });
        self.status = format!("Flashing {}...", p.key);
        let tx_log = tx.clone();
        thread::spawn(move || {
            let mut log = |s: String| {
                let _ = tx_log.send(Msg::Log(s));
            };
            match flasher.flash(p, false, &mut log) {
                Ok(()) => {
                    let _ = tx.send(Msg::Done(Ok(format!("{} flashed successfully.", p.key))));
                }
                Err(e) => {
                    let _ = tx.send(Msg::Done(Err(e)));
                }
            }
        });
    }

    fn start_backup(&mut self) {
        if self.job.is_some() {
            return;
        }
        let flasher = self.flasher.clone();
        let (tx, rx) = channel();
        self.job = Some(Job { rx });
        self.status = "Backing up stock firmware (slow)...".into();
        let tx_log = tx.clone();
        thread::spawn(move || {
            let mut log = |s: String| {
                let _ = tx_log.send(Msg::Log(s));
            };
            match flasher.backup(&mut log) {
                Ok(path) => {
                    let _ = tx.send(Msg::Done(Ok(format!(
                        "Backup saved to {}",
                        path.display()
                    ))));
                }
                Err(e) => {
                    let _ = tx.send(Msg::Done(Err(e)));
                }
            }
        });
    }

    fn poll_job(&mut self) {
        let Some(job) = self.job.take() else {
            return;
        };
        let mut keep = true;
        loop {
            match job.rx.try_recv() {
                Ok(Msg::Log(s)) => self.push_log(s),
                Ok(Msg::Device(info, devid)) => {
                    self.device = Some(info);
                    self.devid = devid;
                }
                Ok(Msg::Done(result)) => {
                    match result {
                        Ok(msg) => {
                            self.push_log(msg.clone());
                            self.status = msg;
                        }
                        Err(e) => {
                            self.push_log(format!("ERROR: {e}"));
                            self.status = format!("Error: {e}");
                        }
                    }
                    keep = false;
                    break;
                }
                Err(TryRecvError::Empty) => break,
                Err(TryRecvError::Disconnected) => {
                    keep = false;
                    break;
                }
            }
        }
        if keep {
            self.job = Some(job);
        }
    }

    fn device_color(&self) -> egui::Color32 {
        match self.device.as_ref().map(|d| d.state) {
            Some(DeviceState::Runtime) => egui::Color32::from_rgb(90, 200, 120),
            Some(DeviceState::Dfu) => egui::Color32::from_rgb(240, 190, 80),
            Some(DeviceState::Absent) => egui::Color32::from_rgb(230, 100, 100),
            None => egui::Color32::GRAY,
        }
    }

    fn draw_top(&mut self, ui: &mut egui::Ui) {
        ui.horizontal(|ui| {
            ui.heading(APP);
            ui.label(format!("v{VERSION}"));
        });
        ui.label("XP-Pen Star 03 v2 / UGEE M708 V2 — PIC32MX230F128H");
        ui.add_space(4.0);
        ui.horizontal(|ui| {
            ui.label("Status:");
            ui.colored_label(self.device_color(), self.status.clone());
            if self.job.is_some() {
                ui.spinner();
            }
        });
        ui.add_space(6.0);
        ui.horizontal(|ui| {
            let enabled = self.job.is_none();
            if ui
                .add_enabled(enabled, egui::Button::new("Check / Refresh"))
                .clicked()
            {
                self.start_check();
            }
            if ui
                .add_enabled(
                    enabled && self.device.as_ref().map(|d| d.state) == Some(DeviceState::Dfu),
                    egui::Button::new("Exit DFU"),
                )
                .clicked()
            {
                self.exit_dfu();
            }
        });
    }

    fn exit_dfu(&mut self) {
        if self.job.is_some() {
            return;
        }
        let flasher = self.flasher.clone();
        let (tx, rx) = channel();
        self.job = Some(Job { rx });
        self.status = "Sending exit-dfu...".into();
        let tx_log = tx.clone();
        thread::spawn(move || {
            let mut log = |s: String| {
                let _ = tx_log.send(Msg::Log(s));
            };
            let result = flasher.device_exit_dfu(&mut log);
            match result {
                Ok(()) => {
                    let _ = tx.send(Msg::Done(Ok("Left DFU mode.".into())));
                }
                Err(e) => {
                    let _ = tx.send(Msg::Done(Err(e)));
                }
            }
        });
    }

    fn draw_device(&self, ui: &mut egui::Ui) {
        egui::Frame::group(ui.style()).show(ui, |ui| {
            ui.horizontal(|ui| {
                ui.strong("Tablet");
                ui.add_space(8.0);
                match self.device.as_ref() {
                    Some(info) => {
                        ui.colored_label(self.device_color(), info.state.label());
                    }
                    None => {
                        ui.colored_label(egui::Color32::GRAY, "press Check / Refresh");
                    }
                }
            });
            if let Some(info) = &self.device {
                egui::Grid::new("device_grid")
                    .num_columns(2)
                    .spacing([18.0, 4.0])
                    .show(ui, |ui| {
                        ui.label("Firmware");
                        ui.monospace(info.firmware.clone().unwrap_or_else(|| "—".into()));
                        ui.end_row();
                        ui.label("MCU DEVID");
                        let devid = match self.devid {
                            Some(id) => format!("0x{id:08X}"),
                            None => "not read".into(),
                        };
                        let color = if self.devid == Some(TARGET_DEVID) {
                            egui::Color32::from_rgb(90, 200, 120)
                        } else if self.devid.is_some() {
                            egui::Color32::from_rgb(230, 100, 100)
                        } else {
                            egui::Color32::GRAY
                        };
                        ui.colored_label(color, devid);
                        ui.end_row();
                        ui.label("Expected");
                        ui.monospace(format!("0x{TARGET_DEVID:08X} · {TARGET_MCU}"));
                        ui.end_row();
                        if let (Some(w), Some(h)) = (info.width, info.height) {
                            ui.label("Active area");
                            ui.monospace(format!("{w} x {h}"));
                            ui.end_row();
                        }
                        if let Some(e) = info.ep82_interval {
                            ui.label("EP82 bInterval");
                            ui.monospace(format!("{e}"));
                            ui.end_row();
                        }
                        ui.label("Expected FW");
                        ui.monospace(format!("{TARGET_FW_PREFIX}_*"));
                        ui.end_row();
                    });
            }
            ui.add_space(4.0);
            ui.small("Checks are read-only. Flashing is guarded by DEVID + SHA256 + CRC verification.");
        });
    }

    fn draw_profiles(&mut self, ui: &mut egui::Ui) {
        ui.strong("Firmware profile");
        ui.add_space(2.0);
        for (i, p) in PROFILES.iter().enumerate() {
            let selected = self.selected == i;
            if ui
                .selectable_label(selected, format!("{}  [{}]", p.title, p.crc))
                .clicked()
            {
                self.selected = i;
            }
            if selected {
                ui.indent("profile_detail", |ui| {
                    ui.label(p.description);
                    ui.small(p.otd);
                    ui.small(format!("SHA256 {}", &p.sha256[..16]));
                });
            }
        }
        ui.add_space(6.0);
        let enabled = self.job.is_none();
        ui.horizontal(|ui| {
            if ui
                .add_enabled(
                    enabled,
                    egui::Button::new(format!("Flash {}", PROFILES[self.selected].key)),
                )
                .clicked()
            {
                self.pen_away = false;
                self.understand = false;
                self.show_confirm = true;
            }
            if ui
                .add_enabled(enabled, egui::Button::new("Backup stock (slow)"))
                .clicked()
            {
                self.backup_note = false;
                self.show_backup_confirm = true;
            }
        });
        if PROFILES[self.selected].key == "p5" {
            ui.small("p5 is experimental. Test it before recommending it to others.");
        }
    }

    fn confirm_window(&mut self, ctx: &egui::Context) {
        if !self.show_confirm {
            return;
        }
        let p = &PROFILES[self.selected];
        let mut open = true;
        let mut start = false;
        let mut cancel = false;
        egui::Window::new("Confirm flash")
            .open(&mut open)
            .collapsible(false)
            .resizable(false)
            .show(ctx, |ui| {
                ui.label(format!("Flash {} — {}?", p.key, p.title));
                ui.add_space(4.0);
                ui.checkbox(&mut self.pen_away, "Pen is lifted at least 5 cm away");
                ui.checkbox(
                    &mut self.understand,
                    "I understand this writes experimental firmware",
                );
                ui.add_space(6.0);
                if p.key == "stock" {
                    ui.colored_label(
                        egui::Color32::from_rgb(240, 190, 80),
                        "Stock image is for recovery. It restores factory ~266 Hz firmware.",
                    );
                }
                ui.add_space(6.0);
                ui.horizontal(|ui| {
                    if ui
                        .add_enabled(
                            self.pen_away && self.understand,
                            egui::Button::new(format!("Flash {}", p.key)),
                        )
                        .clicked()
                    {
                        start = true;
                    }
                    if ui.button("Cancel").clicked() {
                        cancel = true;
                    }
                });
            });
        if start {
            self.show_confirm = false;
            self.start_flash(p);
        }
        if cancel || !open {
            self.show_confirm = false;
        }
    }

    fn backup_window(&mut self, ctx: &egui::Context) {
        if !self.show_backup_confirm {
            return;
        }
        let mut open = true;
        let mut start = false;
        let mut cancel = false;
        egui::Window::new("Backup stock firmware")
            .open(&mut open)
            .collapsible(false)
            .resizable(false)
            .show(ctx, |ui| {
                ui.label("This reads the full 128 KiB flash through the slow bootloader.");
                ui.label("It can take 20-40 minutes and requires a stable USB connection.");
                ui.add_space(4.0);
                ui.checkbox(&mut self.backup_note, "I understand it is slow and will not unplug");
                ui.add_space(6.0);
                ui.horizontal(|ui| {
                    if ui
                        .add_enabled(self.backup_note, egui::Button::new("Start backup"))
                        .clicked()
                    {
                        start = true;
                    }
                    if ui.button("Cancel").clicked() {
                        cancel = true;
                    }
                });
            });
        if start {
            self.show_backup_confirm = false;
            self.start_backup();
        }
        if cancel || !open {
            self.show_backup_confirm = false;
        }
    }

    fn draw_log(&mut self, ui: &mut egui::Ui) {
        ui.horizontal(|ui| {
            ui.strong("Log");
            if ui.button("Clear").clicked() {
                self.log.clear();
            }
            ui.small("Copy this if you need help.");
        });
        egui::ScrollArea::vertical()
            .stick_to_bottom(true)
            .max_height(260.0)
            .show(ui, |ui| {
                for line in &self.log {
                    ui.monospace(line);
                }
            });
    }
}

impl eframe::App for App {
    fn update(&mut self, ctx: &egui::Context, _frame: &mut eframe::Frame) {
        self.poll_job();
        egui::CentralPanel::default().show(ctx, |ui| {
            self.draw_top(ui);
            ui.separator();
            self.draw_device(ui);
            ui.add_space(8.0);
            self.draw_profiles(ui);
            ui.add_space(8.0);
            self.draw_log(ui);
        });
        self.confirm_window(ctx);
        self.backup_window(ctx);
    }
}

pub fn run(flasher: Flasher) -> eframe::Result {
    let options = eframe::NativeOptions {
        viewport: egui::ViewportBuilder::default()
            .with_inner_size([820.0, 760.0])
            .with_min_inner_size([640.0, 560.0]),
        ..Default::default()
    };
    eframe::run_native(
        APP,
        options,
        Box::new(move |_cc| Ok(Box::new(App::new(flasher)))),
    )
}
