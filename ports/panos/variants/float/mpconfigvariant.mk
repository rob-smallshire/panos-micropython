# Every file, main.c included, with panos-pcc's IEEE 754 arithmetic: infinity and NaN work, where the NS32081
# alone would trap. main() must be compiled with it, as it tells the library to give infinities.
PANOS_CFLAGS += --ieee
