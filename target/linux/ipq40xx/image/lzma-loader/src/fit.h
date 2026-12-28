/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef _FIT_H_
#define _FIT_H_

#include <stdint.h>

struct fit_image {
	const char *name;
	const char *compression;
	uint32_t offset;	/* from the start of the FIT */
	uint32_t size;
	uint32_t load;
	uint32_t entry;
	int has_load;
};

uint32_t fit_size(const void *fit);
int fit_init(const void *fit);
int fit_get_image(const char *type, struct fit_image *img);

#endif /* _FIT_H_ */
