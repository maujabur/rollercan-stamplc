# Injeta o hash Git curto no build (FW_GIT). Sem Git, usa "nogit". Não afeta reprodutibilidade do código.
import subprocess
Import("env")  # noqa: F821

def _git(*args):
    try:
        return subprocess.check_output(["git", *args], cwd=env["PROJECT_DIR"], stderr=subprocess.DEVNULL).decode().strip()  # noqa: F821
    except Exception:
        return ""

rev = _git("rev-parse", "--short=9", "HEAD") or "nogit"
dirty = "-dirty" if _git("status", "--porcelain") else ""
env.Append(CPPDEFINES=[("FW_GIT", env.StringifyMacro(rev + dirty))])  # noqa: F821
