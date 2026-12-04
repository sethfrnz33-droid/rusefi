"""Verify critical function placement in a built ESP32-S3 ELF.
Run in the activated ESP-IDF PowerShell: python verify_scheduler_iram.py
"""
import subprocess, pathlib, sys
root=pathlib.Path(__file__).resolve().parent
elfs=list((root/"build-r9").glob("*.elf"))
if len(elfs)!=1:
    sys.exit("Expected exactly one ELF in build-r9; build first.")
output=subprocess.check_output(["xtensa-esp32s3-elf-objdump","-t","-C",str(elfs[0])],text=True)
symbols=("EventQueue::executeOne(","EventQueue::insertTask(","SingleTimerExecutor::onTimerCallback(",
         "SingleTimerExecutor::executeAllPendingActions(","SingleTimerExecutor::schedule(",
         "globalTimerCallback()","getTimeNowNt()","portMicrosecondTimerCallback()",
         "esp32s3SchedulerTicks()","portSetHardwareSchedulerTimer(")
bad=[]
for symbol in symbols:
    matches=[line for line in output.splitlines() if symbol in line and " .iram" in line.replace("\t"," ")]
    if not matches:
        print("MISSING IN IRAM:",symbol)
        bad.append(symbol)
    else:
        print("IRAM:",matches[0])
if bad:
    sys.exit("IRAM placement check failed")
print("Scheduler symbol placement PASS (not a complete cache-disabled safety audit)")
