"""Builds release/RiSPatcher-<version>.zip from the two built DLLs. Run build.cmd and legacy/build.cmd first."""
import sys, zipfile
from pathlib import Path

root = Path(__file__).resolve().parent.parent
version = sys.argv[1]
files = {
    "fomod/info.xml": "fomod/info.xml",
    "fomod/ModuleConfig.xml": "fomod/ModuleConfig.xml",
    "README.md": "README.md",
    "LICENSE.txt": "LICENSE.txt",
    "NOTICE.txt": "NOTICE.txt",
    "core/SKSE/Plugins/RiSPatcher.ini": "dist/SKSE/Plugins/RiSPatcher.ini",
    "names/RiSPatcher_Names_DISTR.ini": "dist/RiSPatcher_Names_DISTR.ini",
    "new/SKSE/Plugins/RiSPatcher.dll": "build/RiSPatcher.dll",
    "older/SKSE/Plugins/RiSPatcher.dll": "build/legacy/RiSPatcher.dll",
}
out = root / "release" / f"RiSPatcher-{version}.zip"
out.parent.mkdir(exist_ok=True)
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
    for name, source in files.items():
        z.write(root / source, name)
print(out)
