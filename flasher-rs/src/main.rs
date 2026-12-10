mod flasher;
mod gui;

use flasher::{profile, Flasher, APP, PROFILES, VERSION};
use std::io::{self, Write};

fn print_help() {
    println!("{APP} v{VERSION}");
    println!();
    println!("Usage:");
    println!("  star03-flasher                 open the GUI");
    println!("  star03-flasher check           detect tablet + read DEVID (read-only)");
    println!("  star03-flasher list            list firmware profiles");
    println!("  star03-flasher flash <key>     flash p1 / p5 / v10 / stock");
    println!("      --yes                      skip the pen-away prompt");
    println!("  star03-flasher backup          slow full stock backup");
    println!("  star03-flasher --version");
    println!();
    println!("Recommended profile: p1 (995 Hz RAW).");
    println!("p5 is experimental; v10 / stock are rollback images.");
}

fn prompt_pen() {
    print!("Lift the pen at least 5 cm away, then press Enter (Ctrl+C to cancel)... ");
    let _ = io::stdout().flush();
    let mut line = String::new();
    let _ = io::stdin().read_line(&mut line);
}

fn console_flash(flasher: &Flasher, key: &str, yes: bool) -> Result<(), String> {
    let p = profile(key).ok_or_else(|| format!("unknown profile: {key}"))?;
    if !yes {
        prompt_pen();
    }
    let mut log = |s: String| println!("{s}");
    flasher.flash(p, false, &mut log)
}

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    if args.iter().any(|a| a == "--version" || a == "-V") {
        println!("{APP} v{VERSION}");
        return;
    }
    if args.iter().any(|a| a == "--help" || a == "-h") {
        print_help();
        return;
    }

    let flasher = match Flasher::new() {
        Ok(f) => f,
        Err(e) => {
            eprintln!("[ERR] {e}");
            std::process::exit(1);
        }
    };

    if args.is_empty() {
        if let Err(e) = gui::run(flasher) {
            eprintln!("[ERR] GUI failed to start: {e}");
            eprintln!("Try the CLI:");
            eprintln!("  star03-flasher --check");
            eprintln!("  star03-flasher flash p1");
        }
        return;
    }

    let cmd = args[0].as_str();
    let yes = args.iter().any(|a| a == "--yes");
    let result = match cmd {
        "check" => flasher.console_check(),
        "list" => {
            println!();
            println!("  {:<7} {:<8} DESCRIPTION", "KEY", "CRC");
            println!("  {}", "-".repeat(78));
            for p in PROFILES {
                let rec = if p.key == "p1" { "  <-- recommended" } else { "" };
                println!("  {:<7} {:<8} {}{}", p.key, p.crc, p.title, rec);
            }
            println!();
            Ok(())
        }
        "flash" => {
            let key = args.get(1).map(|s| s.as_str()).unwrap_or("p1");
            console_flash(&flasher, key, yes)
        }
        "rollback" => console_flash(&flasher, "v10", yes),
        "stock" => console_flash(&flasher, "stock", yes),
        "backup" => {
            let mut log = |s: String| println!("{s}");
            flasher.backup(&mut log).map(|p| {
                println!("Backup: {}", p.display());
            })
        }
        "gui" => {
            if let Err(e) = gui::run(flasher) {
                eprintln!("[ERR] GUI failed to start: {e}");
            }
            Ok(())
        }
        _ => {
            print_help();
            Ok(())
        }
    };

    if let Err(e) = result {
        eprintln!("[ERR] {e}");
        std::process::exit(1);
    }
}
