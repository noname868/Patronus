include ../common/env.mk

60_SRCS = ht60_gen.cpp
CC_SRCS = CuckooTableL60.cc
ZERO_SRCS = zerodat_gen.cpp
128_SRCS = ht128_gen.cpp

all: ht60_gen cc60 zerodat_gen ht128_gen

# XXHASH_INC = -I../deps/xxHash
LDFLAGS = -lxxhash
ht60_gen: ht60_gen.out
	@echo "Compilation finished for ht60_gen."
cc60: cc60.out
	@echo "Compilation finished for cc60."
zerodat_gen: zerodat_gen.out
	@echo "Compilation finished for zerodat_gen."
ht128_gen: ht128_gen.out
	@echo "Compilation finished for ht128_gen."

ht60_gen.out: $(60_SRCS)
	$(CC) $(CFLAGS) $(HLSINC) -g -o ht60_gen.out $(60_SRCS) $(LDFLAGS) 
cc60.out: $(CC_SRCS)
	$(CC) $(CFLAGS) $(HLSINC) -g -o cc60.out $(CC_SRCS) $(LDFLAGS) 
zerodat_gen.out: $(CC_SRCS)
	$(CC) $(CFLAGS) $(HLSINC) -g -o zerodat_gen.out $(ZERO_SRCS) $(LDFLAGS) 
ht128_gen.out: $(128_SRCS)
	$(CC) $(CFLAGS) $(HLSINC) -g -o ht128_gen.out $(128_SRCS) $(LDFLAGS) 

clean:
	@rm -rf ht60_gen.out cc60.out zerodat_gen.out ht128_gen.out