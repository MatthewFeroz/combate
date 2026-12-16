import argparse
import os
from pathlib import Path
import subprocess


root = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description="Fit and inspect Fight Club body studies with Unreal Editor 5.9")
parser.add_argument("directory", help="Study folder in the workshop Content Browser")
parser.add_argument("--measure-only", action="store_true", help="Reopen an existing study")
args = parser.parse_args()
if not args.directory.isascii() or not args.directory.isidentifier():
    parser.error("Use a simple folder name such as Fit01")
folder = root / "Content" / args.directory
if not args.measure_only and folder.exists():
    parser.error("Choose an unused name or pass --measure-only")
if args.measure_only and not folder.is_dir():
    parser.error("Study folder not found")
folder.parent.mkdir(exist_ok=True)
editor = os.environ.get("UE_EDITOR", "/Users/Shared/Epic Games/UE_5.9/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor")
command = [editor, str(root / "FighterWorkshop.uproject"), "-unattended", "-nop4", "-nosound",
           "-nosplash", "-NoRestoreOpenAssetTabs", "-NoAnalytics", "-NoSendUnattendedBugReports",
           "-DisablePlugins=ModelContextProtocol", "-stdout", "-FullStdOutLogOutput"]


def run(script, marker, option, *flags):
    log = root / "Saved" / f"{args.directory}-{script}.log"
    log.parent.mkdir(exist_ok=True)
    print(f"Running {script} in Unreal Editor. Log at {log}", flush=True)
    path = (root / f"{script}.py").as_posix()
    argument = f'{option}="{path}"' if " " in path else f"{option}={path}"
    with log.open("w") as output:
        result = subprocess.run([*command, *flags, argument], stdout=output, stderr=subprocess.STDOUT,
                                env=dict(os.environ, FC_STUDY=args.directory, FC_REQUIRE_DNA="" if args.measure_only else "1"))
    if result.returncode or marker not in log.read_text(errors="replace"):
        raise SystemExit(f"Unreal failed during {script}. See {log}")


if not args.measure_only:
    run("create", "LogPython: FC_CREATED ", "-ExecutePythonScript")
run("measure", "LogPython: FC_VERIFIED ", "-script", "-run=pythonscript", "-AllowCommandletRendering")
print((root / "Saved" / f"{args.directory}.md").read_text(encoding="utf-8"))
