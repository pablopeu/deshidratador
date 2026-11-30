SHELL := /bin/bash
.PHONY: setup build test ports usb ota monitor clean secrets mockup

setup:
	@./scripts/setup.sh
build:
	@./scripts/build.sh
test:
	@./scripts/test.sh
ports:
	@./scripts/device.sh ports
usb: build
	@./scripts/device.sh usb "$(PORT)"
ota: build
	@./scripts/upload-ota.sh "$(or $(HOST),horno-esp32.local)"
monitor:
	@./scripts/device.sh monitor "$(PORT)"
secrets:
	@python3 scripts/check-secrets.py
mockup:
	@bash scripts/mockup.sh
clean:
	@rm -rf -- "$(CURDIR)/build" "$(CURDIR)/build-baseline"
