# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
# Host tests (Linux g++). From app: `make check` (or `make -C tests check`).
#   make -C tests check          build and run every test, then the TSAN run of test_session_lifecycle
#   make -C tests test_sdr       build one test (binary in tests/build/)
#   make -C tests run-test_sdr   build and run one test
#   make -C tests tsan           test_session_lifecycle under ThreadSanitizer only
# Tests run from app, so fixture paths are relative to it.

ROOT := ..
OUT  := build

HOST_CXX ?= g++
INC      := -I$(ROOT)/include -I$(ROOT)/src -I$(ROOT)/tests
CXXFLAGS := -std=gnu++0x -O1 -g -Wall -DNBT_HOST_TEST $(INC)
LDLIBS   := -lpthread -lssl -lcrypto -lm

# Each test and the daemon sources it links (beyond its own .cpp).
SRC_test_aa_proto          := src/wireless_setup.cpp
SRC_test_aa_sensor_msg     :=
SRC_test_car_gear          := src/most/client.cpp tests/fake_dsi_client.cpp
SRC_test_hotspot           :=
SRC_test_ram_log           :=
SRC_test_bcl_detect        := src/wireless_setup.cpp
SRC_test_ccs_config        :=
SRC_test_ccs_decoder       :=
SRC_test_ccs_input         := src/car/ccs_input.cpp src/most/client.cpp tests/fake_dsi_client.cpp
SRC_test_frame_queue       :=
SRC_test_frame_pace        :=
SRC_test_input_activity    := src/car/input_activity.cpp src/car/ccs_input.cpp src/most/client.cpp tests/fake_dsi_client.cpp
SRC_test_dce_rules         :=
SRC_test_phone_scan        :=
# Includes video_manager.cpp and video/dce_player.cpp itself, with stand-ins for the hardware.
SRC_test_own_video         :=
SRC_test_media_msgs        :=
SRC_test_mfl               :=
SRC_test_carplay_sound     := src/most/client.cpp tests/fake_dsi_client.cpp
SRC_test_phone_source      := src/most/client.cpp tests/fake_dsi_client.cpp
SRC_test_touch_pad         := src/most/client.cpp tests/fake_dsi_client.cpp
SRC_test_car_calls         := src/most/client.cpp tests/fake_dsi_client.cpp
SRC_test_phone_link        := src/most/client.cpp tests/fake_dsi_client.cpp
SRC_test_car_cameras       := src/most/client.cpp tests/fake_dsi_client.cpp
SRC_test_most_client       := src/most/client.cpp tests/fake_dsi_client.cpp
SRC_test_most_msg          :=
SRC_test_most_reassembler  :=
SRC_test_most_registry     :=
SRC_test_most_router       :=
SRC_test_most_trace        := src/most/client.cpp src/most/trace.cpp tests/fake_dsi_client.cpp
SRC_test_neutral_resume    :=
SRC_test_keyframe_ask      :=
SRC_test_ptt               :=
SRC_test_screenshot_png    :=
SRC_test_screenshot_cmd    := src/screenshot.cpp
SRC_test_aa_mic            := src/aa_mic.cpp src/aa_session.cpp src/crash_handler.cpp src/sdr_builder.cpp
SRC_test_car_file          :=
SRC_test_car_gps           := src/car/geoid.cpp src/car/gps.cpp src/most/client.cpp tests/fake_dsi_client.cpp
SRC_test_car_vehicle       := src/car/vehicle.cpp src/most/client.cpp tests/fake_dsi_client.cpp
SRC_test_sdr               := src/sdr_builder.cpp
SRC_test_bt_addr           := src/sdr_builder.cpp
SRC_test_aa_certificate    :=
SRC_test_session_phone     := src/aa_cryptor.cpp src/aa_session.cpp src/crash_handler.cpp src/sdr_builder.cpp
SRC_test_session_control   := src/aa_cryptor.cpp src/aa_session.cpp src/crash_handler.cpp src/sdr_builder.cpp
SRC_test_session_fragments := src/aa_session.cpp src/crash_handler.cpp src/sdr_builder.cpp
SRC_test_session_lifecycle := src/aa_cryptor.cpp src/aa_session.cpp src/crash_handler.cpp src/sdr_builder.cpp
SRC_test_session_bye       := src/aa_session.cpp src/crash_handler.cpp src/sdr_builder.cpp
SRC_test_session_focus     := src/aa_session.cpp src/crash_handler.cpp src/sdr_builder.cpp
SRC_test_session_cable_quiet := src/aa_session.cpp src/crash_handler.cpp src/sdr_builder.cpp
SRC_test_session_owner     :=
SRC_test_spp_rereg         :=
SRC_test_bt_pairing        := src/aa_session.cpp src/crash_handler.cpp src/sdr_builder.cpp
SRC_test_session_sensors   := src/crash_handler.cpp src/sdr_builder.cpp
SRC_test_session_rx_timeout := src/crash_handler.cpp src/sdr_builder.cpp
SRC_test_tcp_server        := src/tcp_server.cpp src/wireless_setup.cpp
SRC_test_usb_accessory     := src/tcp_server.cpp src/usb_accessory.cpp src/usb_direct.cpp src/wireless_setup.cpp
SRC_test_volume_input      := src/car/volume_input.cpp src/car/ccs_input.cpp src/most/client.cpp tests/fake_dsi_client.cpp
SRC_test_volume_level      :=
SRC_test_wpp               := src/wireless_setup.cpp
SRC_test_idrive_reboot     :=
SRC_test_id4_bt            := src/id4_bt.cpp src/wireless_setup.cpp src/gcf_client.cpp
SRC_test_id4_chain         := src/id4_bt.cpp src/wireless_setup.cpp src/gcf_client.cpp src/tcp_server.cpp
SRC_test_rhmiapp_id4       :=
SRC_test_idrive_key_hold   :=
SRC_test_aa_back_home      :=
SRC_test_phone_front       :=
SRC_test_cluster_arrows    :=
SRC_test_keys_back         :=
SRC_test_quick_keys        := src/car/input_activity.cpp src/car/ccs_input.cpp src/car/volume_input.cpp src/most/client.cpp tests/fake_dsi_client.cpp
SRC_test_usb_direct_unplug :=
SRC_test_usb_sticks        :=
SRC_test_wheel_songs       :=
SRC_test_rhmiapp_cp4       :=
SRC_test_aa_volume_bar     :=
SRC_test_rebuild_hold      :=
SRC_test_id4_cluster       :=
SRC_test_id4_cluster_kinds :=
SRC_test_screen_nav        :=
SRC_test_screen_nav_unit   :=
SRC_test_log_keep          :=
SRC_test_idrive_places     :=
SRC_test_cluster_song      :=

# Arguments some tests take (paths relative to app).
ARGS_test_ccs_decoder := tests/fixtures/controls_2026-10-22_e5.txt
ARGS_test_ccs_input   := tests/fixtures/controls_2026-10-23_push.txt

TESTS := $(patsubst SRC_%,%,$(filter SRC_test_%,$(.VARIABLES)))

.PHONY: all check tsan clean $(TESTS) $(addprefix run-,$(TESTS)) run-test_media_payload run-test_aa_proto32 run-test_schema
all: $(TESTS)

check: $(addprefix run-,$(TESTS)) run-test_aa_proto32 run-test_media_payload run-test_schema run-test_screenshot_png_py tsan
	@echo "[CHECK] all host tests passed"

.PHONY: run-test_screenshot_png_py
run-test_screenshot_png_py: $(OUT)/test_screenshot_png
	@python3 test_screenshot_png.py $<

$(OUT):
	@mkdir -p $(OUT)

srcs = $(addprefix $(ROOT)/,$(SRC_$(1)))

# The headers in a step of their own: -MMD with several sources keeps only the last one's, and a changed header would then not be built in.
define TEST_RULES
$(1): $(OUT)/$(1)
$(OUT)/$(1): $(1).cpp $$(call srcs,$(1)) | $(OUT)
	$$(HOST_CXX) $$(CXXFLAGS) -o $$@ $(1).cpp $$(call srcs,$(1)) $$(LDLIBS)
	@$$(HOST_CXX) $$(CXXFLAGS) -MM -MP -MT $$@ $(1).cpp $$(call srcs,$(1)) > $$@.d
run-$(1): $(OUT)/$(1)
	@cd $(ROOT) && tests/$(OUT)/$(1) $$(ARGS_$(1)) > tests/$(OUT)/$(1).log 2>&1 \
	  && echo "[PASS] $(1)" || { echo "[FAIL] $(1) (tests/$(OUT)/$(1).log)"; tail -20 tests/$(OUT)/$(1).log; exit 1; }
endef
$(foreach t,$(TESTS),$(eval $(call TEST_RULES,$(t))))

run-test_rhmiapp_cp4: run-test_rhmiapp_id4   # the same port and files in /tmp
$(OUT)/test_own_video: CXXFLAGS += -I$(ROOT)/tests/qnx_stub
$(OUT)/test_usb_accessory: CXXFLAGS += -DNBT_SLOW_RETRY_S=14
$(OUT)/test_usb_direct_unplug: CXXFLAGS += -I$(ROOT)/tests/qnx_aoap

# For the .tsan one below, which has no such step, and for stub_cryptor.hpp.
SESSION_DEPS := $(ROOT)/src/aa_session.cpp $(ROOT)/src/aa_session.hpp $(ROOT)/src/aa_sensor_msg.hpp $(ROOT)/src/aa_proto.hpp
$(OUT)/test_quick_keys: $(addprefix $(ROOT)/src/,quick_open.hpp car/quick_keys.hpp car/cameras.hpp most/client.hpp)
$(OUT)/test_session_sensors: $(SESSION_DEPS) stub_cryptor.hpp
$(OUT)/test_session_rx_timeout: $(SESSION_DEPS) stub_cryptor.hpp
$(OUT)/test_session_bye $(OUT)/test_session_focus $(OUT)/test_session_cable_quiet: $(SESSION_DEPS) stub_cryptor.hpp
$(OUT)/test_aa_certificate: $(ROOT)/src/aa_cryptor.cpp $(ROOT)/src/aa_cryptor.hpp
$(OUT)/test_session_phone $(OUT)/test_session_control $(OUT)/test_session_fragments $(OUT)/test_session_lifecycle: $(SESSION_DEPS)
$(OUT)/test_session_lifecycle.tsan: $(SESSION_DEPS)

# Frames are not really encrypted in this one, so it can script the phone without a TLS handshake.
$(OUT)/test_session_bye $(OUT)/test_session_focus $(OUT)/test_session_cable_quiet: CXXFLAGS += -include stub_cryptor.hpp
$(OUT)/test_bt_pairing: CXXFLAGS += -include stub_cryptor.hpp
$(OUT)/test_session_fragments: CXXFLAGS += -include stub_cryptor.hpp
$(OUT)/test_session_fragments $(OUT)/test_bt_pairing: stub_cryptor.hpp
# The pretend sound library is found next to the test.
$(OUT)/test_aa_mic: $(SESSION_DEPS) stub_cryptor.hpp $(OUT)/a2i/liba2i_client.so
$(OUT)/test_aa_mic: CXXFLAGS += -include stub_cryptor.hpp -Wl,-rpath,'$$ORIGIN/a2i'
$(OUT)/test_aa_mic: LDLIBS += -ldl
$(OUT)/a2i/liba2i_client.so: fake_a2i.c $(ROOT)/src/carplay/cp_a2i.h
	mkdir -p $(OUT)/a2i && gcc -shared -fPIC -I$(ROOT)/src/carplay -o $@ fake_a2i.c -lm


# The read guard of nbt-aad --screenshot, 1 s in its test.
$(OUT)/test_screenshot_cmd: CXXFLAGS += -DNBT_SCREENSHOT_TIMEOUT_S=1

# Compiles the payload-boundary block out of aa_session.cpp itself.
run-test_media_payload: | $(OUT)
	@cd $(ROOT) && python3 tests/test_media_payload.py > tests/$(OUT)/test_media_payload.log 2>&1 \
	  && echo "[PASS] test_media_payload.py" || { echo "[FAIL] test_media_payload.py"; tail -20 tests/$(OUT)/test_media_payload.log; exit 1; }

# The messages our code builds, decoded by protoc against proto/. Host only: the daemon's build doesn't use protoc.
DUMP_SRCS := dump_messages.cpp $(ROOT)/src/sdr_builder.cpp $(ROOT)/src/wireless_setup.cpp
$(OUT)/dump_messages: $(DUMP_SRCS) | $(OUT)
	$(HOST_CXX) $(CXXFLAGS) -MMD -MP -MF $@.d -o $@ $(DUMP_SRCS) $(LDLIBS)
run-test_schema: $(OUT)/dump_messages
	@if command -v protoc > /dev/null 2>&1; then \
	  cd $(ROOT) && python3 tests/test_schema.py tests/$(OUT)/dump_messages > tests/$(OUT)/test_schema.log 2>&1 \
	  && echo "[PASS] test_schema.py" || { echo "[FAIL] test_schema.py"; tail -20 tests/$(OUT)/test_schema.log; exit 1; }; \
	else echo "[SKIP] test_schema.py: protoc not installed"; fi

# The car's size_t is 32 bits, and some length bugs only show there. Skipped without a 32-bit toolchain.
run-test_aa_proto32: | $(OUT)
	@if echo 'int main(){std::string s;return (int)s.size();}' | $(HOST_CXX) -m32 -include string -x c++ -o /dev/null - 2>/dev/null; then \
	  $(HOST_CXX) -m32 $(CXXFLAGS) -o $(OUT)/test_aa_proto32 test_aa_proto.cpp $(call srcs,test_aa_proto) -lpthread \
	  && cd $(ROOT) && tests/$(OUT)/test_aa_proto32 > tests/$(OUT)/test_aa_proto32.log 2>&1 \
	  && echo "[PASS] test_aa_proto (32-bit)" || { echo "[FAIL] test_aa_proto (32-bit) (tests/$(OUT)/test_aa_proto32.log)"; exit 1; }; \
	else echo "[SKIP] test_aa_proto (32-bit): no -m32 toolchain"; fi

# 400 session cycles under ThreadSanitizer.
TSAN_SRCS := test_session_lifecycle.cpp $(call srcs,test_session_lifecycle)
$(OUT)/test_session_lifecycle.tsan: $(TSAN_SRCS) | $(OUT)
	$(HOST_CXX) $(CXXFLAGS) -fsanitize=thread -MMD -MP -MF $@.d -o $@ $(TSAN_SRCS) $(LDLIBS)
tsan: $(OUT)/test_session_lifecycle.tsan
	@cd $(ROOT) && TSAN_OPTIONS=halt_on_error=1 setarch -R tests/$(OUT)/test_session_lifecycle.tsan \
	  > tests/$(OUT)/test_session_lifecycle.tsan.log 2>&1 \
	  && echo "[PASS] test_session_lifecycle (TSAN)" \
	  || { echo "[FAIL] test_session_lifecycle (TSAN)"; tail -30 tests/$(OUT)/test_session_lifecycle.tsan.log; exit 1; }

clean:
	rm -rf $(OUT)

-include $(wildcard $(OUT)/*.d)
