"""Compile one translation unit with the project's VC6 flags."""
import os
import subprocess

import config

_FLAGS = None
_ENV = {}


def compile_tu(text, original_path, work_dir, timeout=120):
    """Compile `text` as if it were `original_path`; returns (obj path or None, compiler output).

    The text is written to `work_dir` under the original's file name, with a
    #line directive so __FILE__ and diagnostics keep the original path. The
    original's directory is put first on the include path so its local
    "quoted" includes resolve as they do in the real build.
    """
    global _FLAGS
    if _FLAGS is None:
        _FLAGS = config.compile_flags()
    os.makedirs(work_dir, exist_ok=True)
    tmp = os.path.join(work_dir, "tmp")
    os.makedirs(tmp, exist_ok=True)
    env = _ENV.get(tmp)
    if env is None:
        env = _ENV[tmp] = config.compile_env(tmp)
    name = os.path.basename(original_path)
    src = os.path.join(work_dir, name)
    obj = os.path.join(work_dir, os.path.splitext(name)[0] + ".obj")
    if os.path.exists(obj):
        os.remove(obj)
    with open(src, "w", encoding="latin-1", newline="\n") as f:
        f.write('#line 1 "%s"\n' % original_path.replace("\\", "\\\\"))
        f.write(text)
    cmd = [config.cl_exe(), "/I" + os.path.dirname(original_path)] + _FLAGS + ["/Fo" + obj, src]
    try:
        r = subprocess.run(cmd, env=env, capture_output=True, text=True, errors="replace", timeout=timeout,
                           cwd=work_dir)  # cl.exe inherits the worker's below-normal/idle priority
    except subprocess.TimeoutExpired:
        return None, "timeout"
    out = r.stdout + r.stderr
    if r.returncode != 0 or not os.path.exists(obj):
        return None, out
    return obj, out
