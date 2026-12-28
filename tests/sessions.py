"""Reopen the same native tab lists across two real Dolphin processes."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import preview


def main():
    module, driver = map(Path, sys.argv[1:])
    with tempfile.TemporaryDirectory(prefix="dolphin-design-qa-") as directory:
        home = Path(directory)
        env = preview.make_profile(home)
        preview.samples(home)
        env.update(QT_QPA_PLATFORM="offscreen", XDG_RUNTIME_DIR=directory, DOLPHIN_DESIGN_QA=directory,
                   DOLPHIN_DESIGN_LANGUAGE="en", LC_ALL="C", LANGUAGE="en")
        windows = {"A": [home, home / "Images", home / "Documents"], "B": [home, home / "Documents", home / "Images"]}

        def run(name, phase):
            local = dict(env, DOLPHIN_QA_WINDOW=name, DOLPHIN_QA_PHASE=phase)
            result = preview.start(home, module, local, windows[name], driver=driver)
            if result or not (home / f".{phase}-{name}").is_file():
                raise RuntimeError(f"Window {name} failed during {phase} with exit status {result}")

        with ThreadPoolExecutor(2) as pool:
            for phase, order in (("save", "AB"), ("restore", "BA")):
                tasks = [pool.submit(run, name, phase) for name in order]
                for task in tasks:
                    task.result()


if __name__ == "__main__":
    main()
