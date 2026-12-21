"""Collect license files and Python sources for the packaged USB service."""
import importlib.metadata as meta
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import sys
import sysconfig

dest = Path(sys.argv[1])
with ZipFile(dest/"USB-service-sources.zip", "w", compression=ZIP_DEFLATED) as archive:
    for name in ("bridge", "companion", "live", "permission"):
        archive.write(f"scripts/{name}.py")
    for name in ("build-helper.sh","build-ui.sh","package.sh","notices.py"):
        archive.write("mac/"+name)
    archive.write("requirements.txt")
    for package in ("esptool","pyserial","bitstring","bitarray","cryptography","reedsolo",
                    "intelhex","PyYAML","click","rich","rich-click","markdown-it-py","mdurl",
                    "packaging","cffi","pycparser","pygments","pyinstaller","websockets","pyelftools"):
        try:
            dist=meta.distribution(package)
        except meta.PackageNotFoundError:
            continue
        for file in dist.files or []:
            if ".." in file.parts or file.is_absolute():
                continue
            if file.name.upper().startswith(("LICENSE","COPYING","NOTICE","AUTHORS")) or (
                    package in ("esptool","pyserial","reedsolo","intelhex","bitstring")
                    and file.suffix in (".py",".json",".pyi",".yaml",".toml")):
                source = Path(dist.locate_file(file))
                if source.is_file():
                    archive.write(source, f"{package}-{dist.version}/{file}")
    license_file=Path(sysconfig.get_path("stdlib"))/"LICENSE.txt"
    if license_file.exists():
        archive.write(license_file, "Python/LICENSE.txt")
