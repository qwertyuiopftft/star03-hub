"""No device access. Exercise the Windows launcher and release manifests."""
import contextlib
import io
from pathlib import Path
import sys
from unittest.mock import patch
from subprocess import CompletedProcess

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "dist/star03-osu-cfw-v0.5.2"))
import star03_flasher as fw

for profile in fw.load_manifest()["profiles"]:
    fw.verify_profile_image(profile)

def simulate(args, **kwargs):
    assert args[:3] == ["read", "0xBF80F220", "4"]
    if result:
        Path(args[-1]).write_bytes(result)
    return CompletedProcess(args, 0, "", "")

with patch.object(fw.platform, "system", return_value="Windows"), \
     patch.object(fw, "device_state", return_value=("runtime", "Firmware: UG901_BPU1006_V11")), \
     patch.object(fw, "enter_dfu", return_value=True), patch.object(fw, "run_tool", simulate), \
     patch.object(fw, "run_stream") as writer, contextlib.redirect_stdout(io.StringIO()):
    for result in (b"", b"123", b"1234", b"\x53\x20\xa0\x26"):
        try:
            fw.flash_profile("g6speed", dry_run=True)
        except RuntimeError:
            assert result != bytes.fromhex("5320a026")
        else:
            assert result == bytes.fromhex("5320a026")
        writer.assert_not_called()
print("Native package hashes and simulated Windows chip checks passed")
if "--gui" in sys.argv:
    import hub
    root = hub.tk.Tk()
    root.withdraw()
    view = hub.Hub(root)
    assert str(view.write_btn["state"]) == "disabled"
    view.events.put(("checked", None))
    view.poll()
    assert str(view.write_btn["state"]) == "normal"
    view.events.put(("error", "simulated"))
    view.poll()
    assert str(view.write_btn["state"]) == "disabled"
    root.destroy()
    print("Tk controls passed")
