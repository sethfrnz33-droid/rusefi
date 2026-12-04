"""Apply R19 affinity choices to the existing ESP-IDF 5.3.1 sdkconfig.r9.
Preserves every unrelated line; run before idf.py build.
"""
from pathlib import Path
import re
p=Path(__file__).resolve().parent/"sdkconfig.r9"
if not p.is_file():
    raise SystemExit("sdkconfig.r9 not found; existing R18 config required")
choices=[
    ("LWIP_TCPIP_TASK_AFFINITY", "LWIP_TCPIP_TASK_AFFINITY_CPU0"),
    ("ESP_WIFI_TASK_PINNED_TO_CORE", "ESP_WIFI_TASK_PINNED_TO_CORE_0"),
    ("ESP_TIMER_TASK_AFFINITY", "ESP_TIMER_TASK_AFFINITY_CPU0"),
    ("ESP_TIMER_ISR_AFFINITY", "ESP_TIMER_ISR_AFFINITY_CPU0"),
]
original=p.read_text(encoding="utf-8")
lines=original.splitlines()
for prefix,selected in choices:
    # Remove choice alternatives and derived value; Kconfig regenerates them.
    pattern=re.compile(r"^(?:# )?CONFIG_"+prefix+r"(?:_[A-Z0-9_]+)?(?:=| is not set)")
    lines=[line for line in lines if not pattern.match(line)]
    lines.append("CONFIG_"+selected+"=y")
updated="\n".join(lines)+"\n"
if original!=updated:
    backup=p.with_name("sdkconfig.r18-backup")
    if not backup.exists():backup.write_text(original,encoding="utf-8")
    p.write_text(updated,encoding="utf-8")
print("R19: core-0 affinity choices applied; run idf.py build")
