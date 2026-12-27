/* Regression tests for malformed on-disk offsets and block geometry. */
#include "decompress.h"
#include "fs.h"
#include "file.h"
#include "swap.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#define INODE_TABLE_START 96
#define FRAGMENT_DATA_START 384
#define FRAGMENT_METADATA_START 400
#define FRAGMENT_TABLE_START 512

static int write_at(FILE *file, long pos, const void *data, size_t size) {
	return fseek(file, pos, SEEK_SET) == 0 &&
		fwrite(data, 1, size, file) == size;
}

static FILE *make_image(uint32_t block_size, uint16_t block_log) {
	FILE *file = tmpfile();
	struct squashfs_super_block sb;
	struct squashfs_reg_inode inode;
	struct squashfs_fragment_entry frag;
	uint16_t header;
	uint64_t fragment_metadata = FRAGMENT_METADATA_START;
	static const char data[] = "abcdefgh";

	if (!file)
		return NULL;
	memset(&sb, 0, sizeof(sb));
	sb.s_magic = SQUASHFS_MAGIC;
	sb.s_major = SQUASHFS_MAJOR;
	sb.s_minor = SQUASHFS_MINOR;
	sb.compression = ZLIB_COMPRESSION;
	sb.block_size = block_size;
	sb.block_log = block_log;
	sb.fragments = 1;
	sb.root_inode = 0;
	sb.inode_table_start = INODE_TABLE_START;
	sb.fragment_table_start = FRAGMENT_TABLE_START;
	sb.lookup_table_start = SQUASHFS_INVALID_BLK;
	sb.xattr_id_table_start = SQUASHFS_INVALID_BLK;
	sqfs_swapin_super_block(&sb);
	if (!write_at(file, 0, &sb, sizeof(sb)))
		goto error;

	memset(&inode, 0, sizeof(inode));
	inode.inode_type = SQUASHFS_REG_TYPE;
	inode.mode = 0644;
	inode.fragment = 0;
	inode.file_size = 4;
	sqfs_swapin_reg_inode(&inode);
	header = SQUASHFS_COMPRESSED_BIT | sizeof(inode);
	sqfs_swapin16(&header);
	if (!write_at(file, INODE_TABLE_START, &header, sizeof(header)) ||
		!write_at(file, INODE_TABLE_START + sizeof(header), &inode, sizeof(inode)) ||
		!write_at(file, FRAGMENT_DATA_START, data, sizeof(data) - 1))
		goto error;

	memset(&frag, 0, sizeof(frag));
	frag.start_block = FRAGMENT_DATA_START;
	frag.size = SQUASHFS_COMPRESSED_BIT_BLOCK | (sizeof(data) - 1);
	sqfs_swapin_fragment_entry(&frag);
	header = SQUASHFS_COMPRESSED_BIT | sizeof(frag);
	sqfs_swapin16(&header);
	sqfs_swapin64(&fragment_metadata);
	if (!write_at(file, FRAGMENT_METADATA_START, &header, sizeof(header)) ||
		!write_at(file, FRAGMENT_METADATA_START + sizeof(header), &frag, sizeof(frag)) ||
		!write_at(file, FRAGMENT_TABLE_START, &fragment_metadata,
			sizeof(fragment_metadata)) || fflush(file) != 0)
		goto error;
	return file;

error:
	fclose(file);
	return NULL;
}

static int test_block_size(uint32_t size, uint16_t log, sqfs_err expected) {
	FILE *file = make_image(size, log);
	sqfs fs;
	sqfs_err err;
	if (!file)
		return 0;
	err = sqfs_init(&fs, fileno(file), 0);
	if (err == SQFS_OK)
		sqfs_destroy(&fs);
	fclose(file);
	return err == expected;
}

static int test_metadata_offset(void) {
	FILE *file = make_image(SQUASHFS_FILE_SIZE, SQUASHFS_FILE_LOG);
	sqfs fs;
	sqfs_md_cursor cur;
	struct squashfs_base_inode base;
	int ok = 0;
	if (!file)
		return 0;
	if (sqfs_init(&fs, fileno(file), 0) != SQFS_OK)
		goto done;
	sqfs_md_cursor_inode(&cur, 0, fs.sb.inode_table_start);
	if (sqfs_md_read(&fs, &cur, &base, sizeof(base)) != SQFS_OK)
		goto destroy;
	sqfs_md_cursor_inode(&cur, sizeof(struct squashfs_reg_inode),
		fs.sb.inode_table_start);
	if (sqfs_md_read(&fs, &cur, &base, sizeof(base)) != SQFS_ERR)
		goto destroy;
	sqfs_md_cursor_inode(&cur, sizeof(struct squashfs_reg_inode) + 1,
		fs.sb.inode_table_start);
	if (sqfs_md_read(&fs, &cur, &base, sizeof(base)) != SQFS_ERR)
		goto destroy;
	sqfs_md_cursor_inode(&cur, UINT16_MAX, fs.sb.inode_table_start);
	ok = sqfs_md_read(&fs, &cur, &base, sizeof(base)) == SQFS_ERR;
destroy:
	sqfs_destroy(&fs);
done:
	fclose(file);
	return ok;
}

static int test_fragment_offset(void) {
	FILE *file = make_image(SQUASHFS_FILE_SIZE, SQUASHFS_FILE_LOG);
	sqfs fs;
	sqfs_inode inode;
	sqfs_off_t size;
	char buf[8];
	int ok = 0;
	if (!file)
		return 0;
	if (sqfs_init(&fs, fileno(file), 0) != SQFS_OK)
		goto done;
	if (sqfs_inode_get(&fs, &inode, sqfs_inode_root(&fs)) != SQFS_OK)
		goto destroy;
	inode.xtra.reg.frag_off = 2;
	size = 4;
	if (sqfs_read_range(&fs, &inode, 0, &size, buf) != SQFS_OK ||
		size != 4 || memcmp(buf, "cdef", 4) != 0)
		goto destroy;
	inode.xtra.reg.frag_off = 4;
	size = 4;
	if (sqfs_read_range(&fs, &inode, 0, &size, buf) != SQFS_OK ||
		size != 4 || memcmp(buf, "efgh", 4) != 0)
		goto destroy;
	inode.xtra.reg.frag_off = 5;
	memset(buf, 0x55, sizeof(buf));
	size = 4;
	if (sqfs_read_range(&fs, &inode, 0, &size, buf) != SQFS_ERR ||
		buf[0] != 0x55)
		goto destroy;
	inode.xtra.reg.frag_off = UINT32_MAX;
	size = 4;
	ok = sqfs_read_range(&fs, &inode, 0, &size, buf) == SQFS_ERR;
destroy:
	sqfs_destroy(&fs);
done:
	fclose(file);
	return ok;
}

static int test_table_bounds(void) {
	FILE *file = make_image(SQUASHFS_FILE_SIZE, SQUASHFS_FILE_LOG);
	sqfs fs;
	struct squashfs_fragment_entry frag;
	uint32_t fragments = 2;
	uint16_t header;
	int ok = 0;
	if (!file)
		return 0;
	sqfs_swapin32(&fragments);
	if (!write_at(file, offsetof(struct squashfs_super_block, fragments),
			&fragments, sizeof(fragments)) || fflush(file) != 0)
		goto done;
	if (sqfs_init(&fs, fileno(file), 0) != SQFS_OK)
		goto done;
	if (sqfs_frag_entry(&fs, &frag, 0) != SQFS_OK)
		goto destroy;
	if (sqfs_frag_entry(&fs, &frag, 1) != SQFS_ERR)
		goto destroy;
	sqfs_destroy(&fs);

	/* Also reject a truncated metadata block even for entry 0. */
	header = SQUASHFS_COMPRESSED_BIT | 1;
	sqfs_swapin16(&header);
	if (!write_at(file, FRAGMENT_METADATA_START, &header, sizeof(header)) ||
		fflush(file) != 0)
		goto done;
	if (sqfs_init(&fs, fileno(file), 0) != SQFS_OK)
		goto done;
	ok = sqfs_frag_entry(&fs, &frag, 0) == SQFS_ERR;
destroy:
	sqfs_destroy(&fs);
done:
	fclose(file);
	return ok;
}

static int test_oversized_md_block(void) {
	FILE *file = make_image(SQUASHFS_FILE_SIZE, SQUASHFS_FILE_LOG);
	sqfs fs;
	sqfs_inode inode;
	uint16_t header = SQUASHFS_COMPRESSED_BIT | (SQUASHFS_METADATA_SIZE + 1);
	int ok = 0;
	if (!file)
		return 0;
	sqfs_swapin16(&header);
	if (!write_at(file, INODE_TABLE_START, &header, sizeof(header)) ||
		fflush(file) != 0)
		goto done;
	if (sqfs_init(&fs, fileno(file), 0) != SQFS_OK)
		goto done;
	ok = sqfs_inode_get(&fs, &inode, sqfs_inode_root(&fs)) == SQFS_ERR;
	sqfs_destroy(&fs);
done:
	fclose(file);
	return ok;
}

static int test_blockidx_fragment_boundary(void) {
	FILE *file = make_image(4096, 12);
	sqfs fs;
	sqfs_inode inode;
	sqfs_blocklist bl;
	int ok = 0;
	if (!file)
		return 0;
	if (sqfs_init(&fs, fileno(file), 0) != SQFS_OK)
		goto done;
	if (sqfs_inode_get(&fs, &inode, sqfs_inode_root(&fs)) != SQFS_OK)
		goto destroy;
	inode.xtra.reg.file_size = 4088U * 4096U + 4U;
	ok = sqfs_blockidx_blocklist(&fs, &inode, &bl, (sqfs_off_t)4088 * 4096) == SQFS_OK &&
		bl.remain == 0;
destroy:
	sqfs_destroy(&fs);
done:
	fclose(file);
	return ok;
}

static int test_blockidx_bounds(void) {
	FILE *file = make_image(4096, 12);
	static const uint8_t zeros[SQUASHFS_METADATA_SIZE];
	uint16_t header = SQUASHFS_COMPRESSED_BIT | SQUASHFS_METADATA_SIZE;
	long pos = 1024;
	sqfs fs;
	sqfs_inode inode;
	sqfs_blocklist bl;
	int i, ok = 0;

	if (!file)
		return 0;
	sqfs_swapin16(&header);
	for (i = 0; i < 2; ++i) {
		if (!write_at(file, pos, &header, sizeof(header)) ||
			!write_at(file, pos + (long)sizeof(header), zeros, sizeof(zeros)))
			goto done;
		pos += (long)(sizeof(header) + sizeof(zeros));
	}
	if (fflush(file) != 0 || sqfs_init(&fs, fileno(file), 0) != SQFS_OK)
		goto done;
	if (sqfs_inode_get(&fs, &inode, sqfs_inode_root(&fs)) != SQFS_OK)
		goto destroy;

	/* Populate a 1-entry blockidx for a 2100-block file. */
	inode.base.inode_number = 2;
	inode.xtra.reg.frag_idx = SQUASHFS_INVALID_FRAG;
	inode.xtra.reg.file_size = 2100U * 4096U;
	inode.next.block = 1024;
	inode.next.offset = 0;
	if (sqfs_blockidx_blocklist(&fs, &inode, &bl, (sqfs_off_t)2090 * 4096) != SQFS_OK)
		goto destroy;

	/* Different inode with the same inode_number must not reuse the cache. */
	inode.next.offset = 4;
	inode.xtra.reg.file_size = (uint64_t)1 << 40;
	if (sqfs_blockidx_blocklist(&fs, &inode, &bl, (sqfs_off_t)4500 * 4096) != SQFS_ERR)
		goto destroy;

	/* Even on a cache hit at the same cursor, metablock past bp->count must fail. */
	inode.next.offset = 0;
	ok = sqfs_blockidx_blocklist(&fs, &inode, &bl, (sqfs_off_t)4500 * 4096) == SQFS_ERR;
destroy:
	sqfs_destroy(&fs);
done:
	fclose(file);
	return ok;
}

static int test_lzma_short_stream(void) {
	sqfs_decompressor lzma = sqfs_decompressor_get(LZMA_COMPRESSION);
	/* LZMA-alone stream that decompresses to "ABCD" (4 bytes) with an
	 * end-of-payload marker (so lzma_code returns LZMA_STREAM_END). */
	uint8_t in[] = {
		0x5d, 0x00, 0x00, 0x80, 0x00,
		0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		0x00, 0x20, 0x90, 0x84, 0x76, 0xc3, 0xf0, 0x11,
		0xb2, 0xff, 0xfa, 0x1c, 0x80, 0x00
	};
	char out[64];
	size_t outsz;

	if (!lzma)
		return 1;
	outsz = sizeof(out);
	if (lzma(in, sizeof(in), out, &outsz) != SQFS_OK ||
		outsz != 4 || memcmp(out, "ABCD", 4) != 0)
		return 0;

	/* Header claims 64 uncompressed bytes, but stream ends after 4. */
	in[5] = 64;
	outsz = sizeof(out);
	if (lzma(in, sizeof(in), out, &outsz) != SQFS_ERR)
		return 0;

	/* Header claims 2 uncompressed bytes, but stream produces 4. */
	in[5] = 2;
	outsz = sizeof(out);
	return lzma(in, sizeof(in), out, &outsz) == SQFS_ERR;
}

static int test_superblock_read(void) {
	FILE *file;
	sqfs fs;
	int ok;

	/* A failed read is an I/O error, not evidence of a bad format. */
	if (sqfs_init(&fs, (sqfs_fd_t)-1, 0) != SQFS_ERR)
		return 0;

	/* A file too short to hold a superblock is not a squashfs image. */
	file = tmpfile();
	if (!file)
		return 0;
	ok = sqfs_init(&fs, fileno(file), 0) == SQFS_BADFORMAT;
	ok = ok && write_at(file, 0, "hsqs", 4) && fflush(file) == 0;
	ok = ok && sqfs_init(&fs, fileno(file), 0) == SQFS_BADFORMAT;
	fclose(file);
	return ok;
}

/* Read a file whose fragment block claims to be `size` bytes, uncompressed. */
static int test_data_block_size(uint32_t size, sqfs_err expected) {
	FILE *file = make_image(4096, 12);
	sqfs fs;
	sqfs_inode inode;
	struct squashfs_fragment_entry frag;
	sqfs_off_t read_size = 4;
	char buf[4];
	int ok = 0;
	if (!file)
		return 0;
	memset(&frag, 0, sizeof(frag));
	frag.start_block = FRAGMENT_DATA_START;
	frag.size = SQUASHFS_COMPRESSED_BIT_BLOCK | size;
	sqfs_swapin_fragment_entry(&frag);
	/* Pad the image so that reading the block doesn't hit the end of file. */
	if (!write_at(file, FRAGMENT_METADATA_START + sizeof(uint16_t),
			&frag, sizeof(frag)) ||
		!write_at(file, 2 * 4096, "", 1) || fflush(file) != 0)
		goto done;
	if (sqfs_init(&fs, fileno(file), 0) != SQFS_OK)
		goto done;
	if (sqfs_inode_get(&fs, &inode, sqfs_inode_root(&fs)) == SQFS_OK)
		ok = sqfs_read_range(&fs, &inode, 0, &read_size, buf) == expected;
	sqfs_destroy(&fs);
done:
	fclose(file);
	return ok;
}

int main(void) {
	if (!test_block_size(SQUASHFS_FILE_SIZE, SQUASHFS_FILE_LOG, SQFS_OK) ||
		!test_block_size(SQUASHFS_FILE_MAX_SIZE, SQUASHFS_FILE_MAX_LOG, SQFS_OK) ||
		!test_block_size(0, SQUASHFS_FILE_LOG, SQFS_BADFORMAT) ||
		!test_block_size(3, SQUASHFS_FILE_LOG, SQFS_BADFORMAT) ||
		!test_block_size(SQUASHFS_FILE_SIZE, 16, SQFS_BADFORMAT) ||
		!test_block_size(SQUASHFS_FILE_SIZE, UINT16_MAX, SQFS_BADFORMAT) ||
		!test_block_size(SQUASHFS_FILE_MAX_SIZE * 2U, 21, SQFS_BADFORMAT) ||
		!test_metadata_offset() || !test_fragment_offset() ||
		!test_table_bounds() || !test_oversized_md_block() ||
		!test_blockidx_fragment_boundary() || !test_blockidx_bounds() ||
		!test_lzma_short_stream() || !test_superblock_read() ||
		!test_data_block_size(4096, SQFS_OK) ||
		!test_data_block_size(4097, SQFS_ERR)) {
		fprintf(stderr, "malformed image regression test failed\n");
		return 1;
	}
	return 0;
}
