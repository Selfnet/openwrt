// SPDX-License-Identifier: GPL-2.0-only
/*
 * Minimal FIT image parser, just enough to find the kernel and the DTB of
 * the default configuration.
 */

#include <stddef.h>
#include <stdint.h>

#include "fit.h"
#include "lib.h"

#define FDT_MAGIC		0xd00dfeed
#define FDT_BEGIN_NODE		1
#define FDT_END_NODE		2
#define FDT_PROP		3
#define FDT_NOP			4

#define FDT_HDR_TOTALSIZE	4
#define FDT_HDR_OFF_STRUCT	8
#define FDT_HDR_OFF_STRINGS	12
#define FDT_HDR_VERSION		20
#define FDT_HDR_SIZE_STRINGS	32
#define FDT_HDR_SIZE_STRUCT	36

#define ALIGN4(x)		(((x) + 3) & ~3U)

static struct {
	const uint8_t *blob;
	uint32_t totalsize;
	const uint8_t *dt_struct;
	uint32_t struct_size;
	const char *strings;
	uint32_t strings_size;
} fdt;

static uint32_t be32(const void *p)
{
	const uint8_t *b = p;

	return ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) |
	       ((uint32_t)b[2] << 8) | b[3];
}

uint32_t fit_size(const void *fit)
{
	if (be32(fit) != FDT_MAGIC)
		return 0;

	return be32((const uint8_t *)fit + FDT_HDR_TOTALSIZE);
}

int fit_init(const void *fit)
{
	const uint8_t *hdr = fit;
	uint32_t off_struct, off_strings;

	fdt.blob = fit;
	fdt.totalsize = fit_size(fit);
	off_struct = be32(hdr + FDT_HDR_OFF_STRUCT);
	off_strings = be32(hdr + FDT_HDR_OFF_STRINGS);
	fdt.struct_size = be32(hdr + FDT_HDR_SIZE_STRUCT);
	fdt.strings_size = be32(hdr + FDT_HDR_SIZE_STRINGS);

	if (fdt.totalsize < FDT_HDR_SIZE_STRUCT + 4 ||
	    be32(hdr + FDT_HDR_VERSION) < 17 ||
	    off_struct > fdt.totalsize ||
	    fdt.struct_size > fdt.totalsize - off_struct ||
	    off_strings > fdt.totalsize ||
	    fdt.strings_size > fdt.totalsize - off_strings ||
	    !fdt.strings_size || hdr[off_strings + fdt.strings_size - 1])
		return -1;

	fdt.dt_struct = hdr + off_struct;
	fdt.strings = (const char *)hdr + off_strings;

	return 0;
}

/* Returns the offset of the tag following the one at @off */
static int next_tag(int off, uint32_t *tag)
{
	uint32_t len;

	if (off < 0 || (uint32_t)off + 4 > fdt.struct_size)
		return -1;

	*tag = be32(fdt.dt_struct + off);
	off += 4;

	switch (*tag) {
	case FDT_BEGIN_NODE:
		len = strnlen((const char *)fdt.dt_struct + off,
			      fdt.struct_size - off);
		if (off + len >= fdt.struct_size)
			return -1;
		return off + ALIGN4(len + 1);
	case FDT_PROP:
		if ((uint32_t)off + 8 > fdt.struct_size)
			return -1;
		len = be32(fdt.dt_struct + off);
		if (len > fdt.struct_size - off - 8)
			return -1;
		return off + 8 + ALIGN4(len);
	case FDT_END_NODE:
	case FDT_NOP:
		return off;
	default:
		return -1;
	}
}

static int find_subnode(int parent, const char *name)
{
	uint32_t tag = 0;
	int depth = 0;
	int off, next;

	if (parent < 0)
		return -1;

	off = next_tag(parent, &tag);
	if (tag != FDT_BEGIN_NODE)
		return -1;

	while ((next = next_tag(off, &tag)) >= 0) {
		if (tag == FDT_BEGIN_NODE) {
			if (!depth &&
			    !strcmp((const char *)fdt.dt_struct + off + 4, name))
				return off;
			depth++;
		} else if (tag == FDT_END_NODE) {
			if (!depth--)
				return -1;
		}
		off = next;
	}

	return -1;
}

static const void *get_prop(int node, const char *name, uint32_t *len)
{
	uint32_t tag, nameoff;
	int off, next;

	if (node < 0)
		return NULL;

	off = next_tag(node, &tag);

	/* Properties always precede subnodes */
	while ((next = next_tag(off, &tag)) >= 0) {
		if (tag == FDT_PROP) {
			nameoff = be32(fdt.dt_struct + off + 8);
			if (nameoff < fdt.strings_size &&
			    !strcmp(fdt.strings + nameoff, name)) {
				*len = be32(fdt.dt_struct + off + 4);
				return fdt.dt_struct + off + 12;
			}
		} else if (tag != FDT_NOP) {
			break;
		}
		off = next;
	}

	return NULL;
}

static const char *get_string(int node, const char *name)
{
	const char *s;
	uint32_t len;

	s = get_prop(node, name, &len);
	if (!s || !len || s[len - 1])
		return NULL;

	return s;
}

static int get_u32(int node, const char *name, uint32_t *val)
{
	const void *p;
	uint32_t len;

	p = get_prop(node, name, &len);
	if (!p || len != 4)
		return -1;

	*val = be32(p);

	return 0;
}

int fit_get_image(const char *type, struct fit_image *img)
{
	const char *name;
	const uint8_t *data;
	uint32_t len, pos;
	int conf, node;

	conf = find_subnode(0, "configurations");
	name = get_string(conf, "default");
	if (!name)
		return -1;

	name = get_string(find_subnode(conf, name), type);
	if (!name)
		return -1;

	node = find_subnode(find_subnode(0, "images"), name);
	if (node < 0)
		return -1;

	data = get_prop(node, "data", &len);
	if (data) {
		img->offset = data - fdt.blob;
		img->size = len;
	} else if (!get_u32(node, "data-size", &img->size)) {
		/* External data, see "mkimage -E" */
		if (!get_u32(node, "data-position", &pos))
			img->offset = pos;
		else if (!get_u32(node, "data-offset", &pos))
			img->offset = ALIGN4(fdt.totalsize) + pos;
		else
			return -1;
	} else {
		return -1;
	}

	img->name = name;
	img->compression = get_string(node, "compression");
	if (!img->compression)
		img->compression = "none";

	img->has_load = !get_u32(node, "load", &img->load);
	if (get_u32(node, "entry", &img->entry))
		img->entry = img->load;

	return 0;
}
