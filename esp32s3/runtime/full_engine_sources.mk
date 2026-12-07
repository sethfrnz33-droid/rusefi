# Resolve the upstream application source set, using GNU make from firmware/.
PROJECT_DIR := $(CURDIR)
RUSEFI_LIB := $(PROJECT_DIR)/libfirmware
CPU_ARCH := XTENSA
CPU_HWLAYER_DIR := $(PROJECT_DIR)/hw_layer/ports/esp32s3
EFI_LUA_LOOKUP := TRUE
GENERATED_ENUMS_DIR := $(PROJECT_DIR)/controllers/algo
CONTORLLERS_DIR := $(PROJECT_DIR)/controllers
include $(PROJECT_DIR)/common.mk
include $(PROJECT_DIR)/common_libfirmware.mk
include $(PROJECT_DIR)/console/binary/tunerstudio.mk
include $(PROJECT_DIR)/controllers/modules/modules.mk
.PHONY: list
list:
	@printf '%s\n' $(sort $(ALLCPPSRC) $(ALLCSRC) $(HW_LAYER_DRIVERS_CORE_CPP) $(HW_LAYER_DRIVERS_CPP) $(HW_LAYER_DRIVERS_CORE) $(HW_LAYER_DRIVERS) $(CONSOLE_SRC_CPP) $(RUSEFI_LIB_CPP) $(RUSEFI_LIB_C) $(DEV_SRC) $(DEV_SRC_CPP) $(MODULES_CPPSRC) $(PROJECT_DIR)/main.cpp $(PROJECT_DIR)/rusefi.cpp)
