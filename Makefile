SHELL := /bin/zsh

-include panel.local.mk

HOST_BUILD_DIR ?= /tmp/easyiot-panel-host-tests
HOST_CMAKE ?= /opt/homebrew/bin/cmake
HOST_NINJA ?= /opt/homebrew/bin/ninja
HOST_PYTHON ?= /opt/homebrew/bin/python3
FLASH_BAUD ?= 460800
NATIVE_PATH ?= /opt/homebrew/bin:/usr/bin:/bin:/usr/sbin:/sbin
IDF_PYTHON_ENV_PATH ?=
STATUS := tools/panel_terminal.sh
IDF_RUN := tools/run_idf.sh
PORT_SELECT := tools/select_panel_port.py
PORT_GUARD := tools/panel_port_guard.py
SELECTED_FLASH_BAUD ?= 115200

.PHONY: help setup setup-python configure reconfigure build build-firmware memory-check test source-check metadata check size menuconfig \
	flash-panel monitor-panel flash-monitor-panel \
	flash-d1pro flash-d1l monitor-d1pro monitor-d1l \
	flash-monitor-d1pro flash-monitor-d1l export-test export-candidate \
	verify-test-export verify-candidate-export panel-task-header

.DEFAULT_GOAL := help

# Make visits this shared prerequisite once, even when a task runs several
# stages or the caller requests multiple goals in one command.
setup setup-python configure reconfigure build build-firmware memory-check \
	test source-check metadata export-test export-candidate size \
	flash-panel monitor-panel flash-monitor-panel flash-d1pro flash-d1l \
	monitor-d1pro monitor-d1l: | panel-task-header

panel-task-header:
	@$(STATUS) header

define verify_memory_budget
	@$(STATUS) stage MEMORY "Static internal-RAM and PSRAM BSS budgets"
	@"$(IDF_PYTHON_ENV_PATH)/bin/python" tools/check_memory_budget.py build/easyiot_panel.map
	@$(STATUS) success "Firmware memory budgets passed"
endef

help:
	@echo "EasyIot-Panel developer commands"
	@echo "  make setup                 Initialize pinned Git submodules"
	@echo "  make setup-python          Install the native ESP-IDF Python environment"
	@echo "  make configure             Select the ESP32-S3 target"
	@echo "  make build                 Build and refresh normal firmware export"
	@echo "  make memory-check          Enforce internal-RAM and PSRAM BSS budgets"
	@echo "  make test                  Run all host tests"
	@echo "  make source-check          Run fast source/security checks"
	@echo "  make metadata              Validate milestone version consistency"
	@echo "  make check                 Validate metadata, test, then build"
	@echo "  make export-test           Build and export local test images"
	@echo "  make export-candidate      Export only from a clean source tree"
	@echo "  make verify-test-export    Verify test image checksums"
	@echo "  make verify-candidate-export Verify candidate image checksums"
	@echo "  make size                  Show firmware size"
	@echo "  make menuconfig            Open ESP-IDF configuration"
	@echo "  make flash-panel           Select a connected ESP32-S3 port and flash"
	@echo "  make monitor-panel         Select a connected ESP32-S3 port and monitor"
	@echo "  make flash-monitor-panel   Select once, flash, then monitor"
	@echo "  make flash-d1pro           Build and flash D1Pro ESP32-S3"
	@echo "  make flash-d1l             Build and flash D1L ESP32-S3"
	@echo "  make monitor-d1pro         Monitor D1Pro at 115200 baud"
	@echo "  make monitor-d1l           Monitor D1L at 115200 baud"
	@echo "  make flash-monitor-d1pro   Flash, then monitor D1Pro"
	@echo "  make flash-monitor-d1l     Flash, then monitor D1L"

setup:
	@$(STATUS) stage SETUP "Initialize pinned dependencies"
	git submodule update --init --recursive
	@$(STATUS) success "Dependencies initialized"

setup-python: check-idf-path
	@test -n "$(IDF_PYTHON_ENV_PATH)" || \
		{ echo "Set IDF_PYTHON_ENV_PATH in panel.local.mk"; exit 1; }
	@$(STATUS) stage SETUP "Native ESP-IDF Python environment"
	@env PATH="$(NATIVE_PATH)" \
		IDF_PYTHON_ENV_PATH="$(IDF_PYTHON_ENV_PATH)" \
		"$(HOST_PYTHON)" "$(IDF_PATH)/tools/idf_tools.py" \
		install-python-env --features core
	@$(STATUS) success "Native ESP-IDF Python environment is ready"

configure: check-idf
	@$(STATUS) stage CONFIGURE "ESP32-S3 target"
	@IDF_PATH="$(IDF_PATH)" IDF_PYTHON_ENV_PATH="$(IDF_PYTHON_ENV_PATH)" \
		NATIVE_PATH="$(NATIVE_PATH)" $(IDF_RUN) set-target esp32s3
	@$(STATUS) success "ESP32-S3 target configured"

reconfigure: check-idf
	@$(STATUS) stage RECONFIGURE "Refresh ESP-IDF build files"
	@IDF_PATH="$(IDF_PATH)" IDF_PYTHON_ENV_PATH="$(IDF_PYTHON_ENV_PATH)" \
		NATIVE_PATH="$(NATIVE_PATH)" $(IDF_RUN) reconfigure
	@$(STATUS) success "Build files refreshed"

build: build-firmware
	@$(STATUS) stage EXPORT "Refresh versioned normal firmware images"
	@"$(HOST_PYTHON)" tools/export_panel_firmware.py publish --channel firmware

build-firmware: check-idf
	@$(STATUS) stage BUILD "D1S / D1L / D1Pro application image"
	@IDF_PATH="$(IDF_PATH)" IDF_PYTHON_ENV_PATH="$(IDF_PYTHON_ENV_PATH)" \
		NATIVE_PATH="$(NATIVE_PATH)" $(IDF_RUN) build
	$(verify_memory_budget)
	@$(STATUS) firmware build/easyiot_panel.bin

memory-check: check-idf
	$(verify_memory_budget)

test: check-idf
	@$(STATUS) stage TEST "Bounded host protocol and state suites"
	@IDF_PATH="$(IDF_PATH)" "$(HOST_CMAKE)" -S tests/host \
		-B "$(HOST_BUILD_DIR)" -G Ninja \
		-DCMAKE_MAKE_PROGRAM="$(HOST_NINJA)"
	@"$(HOST_CMAKE)" --build "$(HOST_BUILD_DIR)"
	@"$(HOST_CMAKE)" --build "$(HOST_BUILD_DIR)" --target test
	@"$(HOST_PYTHON)" -m unittest discover -s tools -p 'test_*.py'
	@$(STATUS) success "All host tests passed"

source-check:
	@$(STATUS) stage CHECK "Source hygiene and credential-safe logging"
	@"$(HOST_PYTHON)" tools/check_project.py
	@$(STATUS) success "Source checks passed"

metadata: source-check
	@$(STATUS) stage METADATA "Milestone version consistency"
	@"$(HOST_CMAKE)" -P tools/check_project_metadata.cmake
	@"$(HOST_PYTHON)" tools/generate_light_logo.py --check
	@$(STATUS) success "Project metadata is consistent"

check: metadata test build-firmware

export-test: check
	@$(STATUS) stage EXPORT "Versioned test firmware images"
	@"$(HOST_PYTHON)" tools/export_panel_firmware.py publish --channel test

export-candidate: check
	@$(STATUS) stage EXPORT "Clean-source candidate firmware images"
	@"$(HOST_PYTHON)" tools/export_panel_firmware.py publish --channel candidate

verify-test-export:
	@"$(HOST_PYTHON)" tools/export_panel_firmware.py verify --channel test

verify-candidate-export:
	@"$(HOST_PYTHON)" tools/export_panel_firmware.py verify --channel candidate

size: check-idf
	@$(STATUS) stage SIZE "ESP32-S3 memory usage"
	@IDF_PATH="$(IDF_PATH)" IDF_PYTHON_ENV_PATH="$(IDF_PYTHON_ENV_PATH)" \
		NATIVE_PATH="$(NATIVE_PATH)" $(IDF_RUN) size
	@$(STATUS) firmware build/easyiot_panel.bin

menuconfig: check-idf
	@IDF_PATH="$(IDF_PATH)" IDF_PYTHON_ENV_PATH="$(IDF_PYTHON_ENV_PATH)" \
		NATIVE_PATH="$(NATIVE_PATH)" $(IDF_RUN) menuconfig

flash-panel: build
	@set -e; \
	port="$$("$(HOST_PYTHON)" "$(PORT_SELECT)")"; \
		"$(HOST_PYTHON)" "$(PORT_GUARD)" "$$port" --release-owned-monitor; \
		$(STATUS) device FLASH "Selected panel" "$$port"; \
		IDF_PATH="$(IDF_PATH)" IDF_PYTHON_ENV_PATH="$(IDF_PYTHON_ENV_PATH)" \
		NATIVE_PATH="$(NATIVE_PATH)" $(IDF_RUN) -p "$$port" \
		-b "$(SELECTED_FLASH_BAUD)" flash; \
		$(STATUS) success "Selected panel ESP32-S3 flash verified"

monitor-panel: check-idf
	@set -e; \
	port="$$("$(HOST_PYTHON)" "$(PORT_SELECT)")"; \
		"$(HOST_PYTHON)" "$(PORT_GUARD)" "$$port"; \
		$(STATUS) device MONITOR "Selected panel" "$$port"; \
		IDF_PATH="$(IDF_PATH)" IDF_PYTHON_ENV_PATH="$(IDF_PYTHON_ENV_PATH)" \
		NATIVE_PATH="$(NATIVE_PATH)" $(IDF_RUN) -p "$$port" \
		monitor --no-reset

flash-monitor-panel: build
	@set -e; \
	port="$$("$(HOST_PYTHON)" "$(PORT_SELECT)")"; \
		"$(HOST_PYTHON)" "$(PORT_GUARD)" "$$port" --release-owned-monitor; \
		$(STATUS) device FLASH "Selected panel" "$$port"; \
		IDF_PATH="$(IDF_PATH)" IDF_PYTHON_ENV_PATH="$(IDF_PYTHON_ENV_PATH)" \
		NATIVE_PATH="$(NATIVE_PATH)" $(IDF_RUN) -p "$$port" \
		-b "$(SELECTED_FLASH_BAUD)" flash; \
		$(STATUS) success "Selected panel ESP32-S3 flash verified"; \
		$(STATUS) device MONITOR "Selected panel" "$$port"; \
		IDF_PATH="$(IDF_PATH)" IDF_PYTHON_ENV_PATH="$(IDF_PYTHON_ENV_PATH)" \
		NATIVE_PATH="$(NATIVE_PATH)" $(IDF_RUN) -p "$$port" \
		monitor --no-reset

flash-d1pro: build check-d1pro-port
	@$(STATUS) device FLASH D1Pro "$(D1PRO_PORT)"
	@IDF_PATH="$(IDF_PATH)" IDF_PYTHON_ENV_PATH="$(IDF_PYTHON_ENV_PATH)" \
		NATIVE_PATH="$(NATIVE_PATH)" $(IDF_RUN) -p "$(D1PRO_PORT)" \
		-b "$(FLASH_BAUD)" flash
	@$(STATUS) success "D1Pro ESP32-S3 flash verified"

flash-d1l: build check-d1l-port
	@$(STATUS) device FLASH D1L "$(D1L_PORT)"
	@IDF_PATH="$(IDF_PATH)" IDF_PYTHON_ENV_PATH="$(IDF_PYTHON_ENV_PATH)" \
		NATIVE_PATH="$(NATIVE_PATH)" $(IDF_RUN) -p "$(D1L_PORT)" \
		-b 115200 flash
	@$(STATUS) success "D1L ESP32-S3 flash verified"

monitor-d1pro: check-idf check-d1pro-port
	@$(STATUS) device MONITOR D1Pro "$(D1PRO_PORT)"
	@IDF_PATH="$(IDF_PATH)" IDF_PYTHON_ENV_PATH="$(IDF_PYTHON_ENV_PATH)" \
		NATIVE_PATH="$(NATIVE_PATH)" $(IDF_RUN) -p "$(D1PRO_PORT)" \
		monitor --no-reset

monitor-d1l: check-idf check-d1l-port
	@$(STATUS) device MONITOR D1L "$(D1L_PORT)"
	@IDF_PATH="$(IDF_PATH)" IDF_PYTHON_ENV_PATH="$(IDF_PYTHON_ENV_PATH)" \
		NATIVE_PATH="$(NATIVE_PATH)" $(IDF_RUN) -p "$(D1L_PORT)" \
		monitor --no-reset

flash-monitor-d1pro: flash-d1pro monitor-d1pro

flash-monitor-d1l: flash-d1l monitor-d1l

.PHONY: check-idf-path check-idf check-d1pro-port check-d1l-port
check-idf-path:
	@test -n "$(IDF_PATH)" -a -f "$(IDF_PATH)/export.sh" || \
		{ echo "Set IDF_PATH in the Git-ignored panel.local.mk"; exit 1; }

check-idf: check-idf-path
	@test -n "$(IDF_PYTHON_ENV_PATH)" \
		-a -x "$(IDF_PYTHON_ENV_PATH)/bin/python" || \
		{ echo "Set a native IDF_PYTHON_ENV_PATH in panel.local.mk"; exit 1; }

check-d1pro-port:
	@case "$(D1PRO_PORT)" in \
		/dev/cu.usbserial-*) ;; \
		*) echo "D1PRO_PORT must be an explicit /dev/cu.usbserial-* ESP32 port"; exit 1 ;; \
	esac
	@test -e "$(D1PRO_PORT)" || \
		{ echo "D1Pro ESP32 port not found: $(D1PRO_PORT)"; exit 1; }

check-d1l-port:
	@case "$(D1L_PORT)" in \
		/dev/cu.usbserial-*) ;; \
		*) echo "D1L_PORT must be an explicit /dev/cu.usbserial-* ESP32 port"; exit 1 ;; \
	esac
	@test -e "$(D1L_PORT)" || \
		{ echo "D1L ESP32 port not found: $(D1L_PORT)"; exit 1; }
