include ../common/env.mk

# binary name
APP = pkt_test

# all source are stored in SRCS-y
SRCS-y := pkt_test.cpp \
          dpdk_init.cpp \
          flowlog.cpp \
		  rtt_data_pre.cpp \
		  de_encrypt.cpp \
		  hashtable.cpp \
		  pkt_gen.cpp \
		  test_client_hello_fc.cpp \
		  test_client_hello_rtt.cpp \
		  test_client_hello_throughput.cpp \
		  test_ics_normal_throughput.cpp \
		  test_ics_normal_rtt.cpp \
		  test_ics_normal_casestudy.cpp \
		  test_ics_normal_rtt_casestudy.cpp \
		  test_encry_normal_throughput.cpp \
		  test_encry_normal_throughput_fromdat.cpp \
		  test_encry_normal_rtt.cpp \
		  test_encry_test_1_throughput.cpp \
		  test_encry_test_1_rtt.cpp \
		  test_encry_test_2.cpp \
		  test_encry_test_3_throughput.cpp \
		  test_encry_test_3_rtt.cpp \
		  test_encry_test_4.cpp \
		  test_encry_test_5.cpp \
		  test_hairpin.cpp
AES_SRCS = ../deps/aes/aes.c

PKGCONF ?= pkg-config

# Build using pkg-config variables if possible
ifneq ($(shell $(PKGCONF) --exists libdpdk && echo 0),0)
$(error "no installation of DPDK found")
endif

all: shared
.PHONY: shared static
shared: build/$(APP)-shared
	ln -sf $(APP)-shared build/$(APP)
static: build/$(APP)-static
	ln -sf $(APP)-static build/$(APP)

PC_FILE := $(shell $(PKGCONF) --path libdpdk 2>/dev/null)

CFLAGS += -g
CFLAGS += $(shell $(PKGCONF) --cflags libdpdk)
# CFLAGS += $(shell $(PKGCONF) --cflags libsecp256k1)
CFLAGS += -I/home/wt/secp256k1_install/include
ifeq ($(shell hostname), node1)
CFLAGS += -I../common/xilinx_include
endif

# SECPLDFLAGS = $(shell $(PKGCONF) --static --libs libsecp256k1)
SECPLDFLAGS = /home/wt/secp256k1_install/lib/libsecp256k1.a

LDFLAGS_SHARED = $(shell $(PKGCONF) --libs libdpdk)
LDFLAGS_STATIC = $(shell $(PKGCONF) --static --libs libdpdk)

LDFLAGS_SHARED += -lpcap
LDFLAGS_STATIC += -lpcap

LDFLAGS += -lssl -lcrypto

# AESINC = -I../deps/aes

ifeq ($(MAKECMDGOALS),static)
# check for broken pkg-config
ifeq ($(shell echo $(LDFLAGS_STATIC) | grep 'whole-archive.*l:lib.*no-whole-archive'),)
$(warning "pkg-config output list does not contain drivers between 'whole-archive'/'no-whole-archive' flags.")
$(error "Cannot generate statically-linked binaries with this version of pkg-config")
endif
endif

CFLAGS += -DALLOW_EXPERIMENTAL_API $(D_IS_NSL)
# $(LDFLAGS)

build/$(APP)-shared: $(SRCS-y) $(AES_SRCS) $(PC_FILE) | build
	$(CC) $(CFLAGS) $(HLSINC) $(SRCS-y) $(AES_SRCS) -o $@  $(SECPLDFLAGS) $(LDFLAGS_SHARED) 

build/$(APP)-static: $(SRCS-y) $(AES_SRCS) $(PC_FILE) | build
	$(CC) $(CFLAGS) $(HLSINC) $(SRCS-y) $(AES_SRCS) -o $@ $(SECPLDFLAGS) $(LDFLAGS_STATIC)

build:
	@mkdir -p $@

.PHONY: clean
clean:
	rm -f build/$(APP) build/$(APP)-static build/$(APP)-shared
	test -d build && rmdir -p build || tru
