/* pt_inflate.h - the sim's raw-deflate decoder (pt_inflate.c). true: exactly out_n bytes came out of a well-formed stream */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
bool pt_inflate_raw(const uint8_t *in, size_t in_n, uint8_t *out, size_t out_n);
