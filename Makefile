CMAKE ?= cmake
BUILD_DIR ?= build
COVERAGE_DIR ?= build-coverage
STAGE_DIR ?= stage
PACKAGE_DIR ?= package
PREFIX ?= /usr

.PHONY: all clean run test coverage stage package

all:
	$(CMAKE) -S . -B $(BUILD_DIR)
	$(CMAKE) --build $(BUILD_DIR) --parallel

clean:
	rm -rf $(BUILD_DIR) $(COVERAGE_DIR) $(STAGE_DIR) $(PACKAGE_DIR)

run:
	./$(BUILD_DIR)/server/hostfsd --config config.json

stage:
	$(CMAKE) -S . -B $(BUILD_DIR) -DCMAKE_INSTALL_PREFIX=$(PREFIX)
	$(CMAKE) --build $(BUILD_DIR) --parallel
	rm -rf $(STAGE_DIR)
	DESTDIR=$(abspath $(STAGE_DIR)) $(CMAKE) --install $(BUILD_DIR)

package: stage
	name=hostfs-$$(cat $(BUILD_DIR)/version) && \
	rm -rf $(PACKAGE_DIR) && \
	mkdir -p $(PACKAGE_DIR)/$$name && \
	cp -R $(STAGE_DIR)/. dist/install.sh $(BUILD_DIR)/dist/uninstall.sh $(PACKAGE_DIR)/$$name/

test: all
	ctest --test-dir $(BUILD_DIR) --output-on-failure

coverage:
	$(CMAKE) -S . -B $(COVERAGE_DIR) -DHOST_COVERAGE=ON
	$(CMAKE) --build $(COVERAGE_DIR) --parallel
	find $(COVERAGE_DIR) -name '*.gcda' -delete
	ctest --test-dir $(COVERAGE_DIR) --output-on-failure
	mkdir -p $(COVERAGE_DIR)/coverage
	gcovr -r . --filter server/src/ --filter server/include/ --filter common/ --filter protocol/src/ --filter protocol/include/ \
		--txt --html-details $(COVERAGE_DIR)/coverage/index.html $(COVERAGE_DIR)
