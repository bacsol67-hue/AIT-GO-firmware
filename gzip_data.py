# PlatformIO pre-script: gzip tömöríti a nagy webes fájlokat LittleFS-re töltés előtt
# Automatikusan lefut a "pio run -t uploadfs" előtt
import gzip
import shutil
import os
Import("env")

DATA_DIR = os.path.join(env.subst("$PROJECT_DIR"), "data")
FILES_TO_COMPRESS = ["app.js", "index.html", "style.css"]

def compress_files(source, target, env):
    if not os.path.isdir(DATA_DIR):
        return
    for fname in FILES_TO_COMPRESS:
        src = os.path.join(DATA_DIR, fname)
        dst = src + ".gz"
        if os.path.isfile(src):
            orig_size = os.path.getsize(src)
            with open(src, "rb") as f_in, gzip.open(dst, "wb", compresslevel=9) as f_out:
                shutil.copyfileobj(f_in, f_out)
            gz_size = os.path.getsize(dst)
            print(f"[GZIP] {fname}: {orig_size} -> {gz_size} byte ({100*gz_size//orig_size}%)")

env.AddPreAction("$BUILD_DIR/${PROGNAME}.bin", compress_files)
env.AddPreAction("uploadfs", compress_files)
