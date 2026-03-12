Import("env")
import os, re

# AsyncTCP WDT patch - automatikusan fut minden build előtt
# A me-no-dev/AsyncTCP 1.1.1-ben az async_tcp task regisztrálja magát
# az ESP32 Task Watchdog-ba. Ha egy callback (pl. onBody sendJson) 
# blokkolja a taskot, a WDT reset-eli az ESP32-t vagy befagyasztja.
# Fix: az esp_task_wdt_add() hívás eltávolítása az async_tcp taskból.

def patch_asynctcp(source, target, env):
    libdeps = env.get("LIBDEPS_DIR", env.get("PROJECT_LIBDEPS_DIR", ""))
    if not libdeps:
        # Fallback: .pio/libdeps keresés
        project_dir = env.get("PROJECT_DIR", ".")
        libdeps = os.path.join(project_dir, ".pio", "libdeps", "m5stack-core2")
    
    # AsyncTCP.cpp keresés
    candidates = [
        os.path.join(libdeps, "AsyncTCP", "src", "AsyncTCP.cpp"),
        os.path.join(libdeps, "AsyncTCP@1.1.1", "src", "AsyncTCP.cpp"),
        os.path.join(libdeps, "m5stack-core2", "AsyncTCP", "src", "AsyncTCP.cpp"),
        os.path.join(libdeps, "m5stack-core2", "AsyncTCP@1.1.1", "src", "AsyncTCP.cpp"),
    ]
    
    asynctcp_path = None
    for c in candidates:
        if os.path.isfile(c):
            asynctcp_path = c
            break
    
    if not asynctcp_path:
        # Rekurzív keresés
        for root, dirs, files in os.walk(libdeps):
            for f in files:
                if f == "AsyncTCP.cpp" and "AsyncTCP" in root:
                    asynctcp_path = os.path.join(root, f)
                    break
            if asynctcp_path:
                break
    
    if not asynctcp_path:
        print("[PATCH] AsyncTCP.cpp nem talalhato - patch kihagyva")
        return
    
    with open(asynctcp_path, "r", encoding="utf-8") as f:
        content = f.read()
    
    if "AITGO_WDT_PATCHED" in content:
        print("[PATCH] AsyncTCP.cpp mar patchelve - kihagyva")
        return
    
    original = content
    
    # Patch 1: esp_task_wdt_add(NULL) eltávolítása
    content = re.sub(
        r'(\s*)(esp_task_wdt_add\s*\(\s*NULL\s*\)\s*;)',
        r'\1// [AITGO_WDT_PATCHED] \2',
        content
    )
    
    # Patch 2: esp_task_wdt_add(xTaskGetCurrentTaskHandle()) eltávolítása
    content = re.sub(
        r'(\s*)(esp_task_wdt_add\s*\(\s*xTaskGetCurrentTaskHandle\s*\(\s*\)\s*\)\s*;)',
        r'\1// [AITGO_WDT_PATCHED] \2',
        content
    )
    
    # Patch 3: esp_task_wdt_delete() eltávolítása (ha volt add, kell delete is)
    content = re.sub(
        r'(\s*)(esp_task_wdt_delete\s*\([^)]*\)\s*;)',
        r'\1// [AITGO_WDT_PATCHED] \2',
        content
    )
    
    if content != original:
        with open(asynctcp_path, "w", encoding="utf-8") as f:
            f.write(content)
        print(f"[PATCH] AsyncTCP.cpp WDT patch alkalmazva: {asynctcp_path}")
    else:
        print(f"[PATCH] AsyncTCP.cpp: nincs patchelendo sor (lehet mas verzio) - {asynctcp_path}")
        # Ha nem talalt patchelni valot, adjunk diagnostikot
        wdt_lines = [i+1 for i, l in enumerate(original.split('\n')) if 'wdt' in l.lower()]
        if wdt_lines:
            print(f"[PATCH] WDT sorok: {wdt_lines}")

env.AddPreAction("buildprog", patch_asynctcp)
env.AddPreAction("upload", patch_asynctcp)