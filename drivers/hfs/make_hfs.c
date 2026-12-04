/*
 * make_hfs: write an empty HFS+ volume, so a card can be formatted without macOS.
 *
 * Why this exists: TWRP carries mke2fs, mkfs.fat and mkexfatfs, but no
 * newfs_hfs. The iOS root filesystem is HFS+, so without this the card cannot
 * be formatted from the tablet at all.
 *
 * It writes the structure a mounted HFS+ volume needs and nothing else: the
 * volume header at offset 1024, a catalog B-tree with one empty leaf node, an
 * extents B-tree with one empty leaf, the allocation bitmap and the volume
 * bitmap. No files, no directories -- the root filesystem is written over the
 * volume afterwards.
 *
 * Freestanding on purpose: it is compiled with the same ARM toolchain as the
 * rest of this repository and runs on the tablet, so it may not depend on a
 * libc it will not find there. Only write(), lseek() and the byte helpers below.
 *
 * Layout follows TN1150, "HFS Plus Volume Format":
 *   offset 1024  volume header (512 bytes)
 *   first 16 KiB of a node: B-tree header node
 *   HFSPlusForkData holds startBlock (allocation block) and blockCount.
 */

#include <fcntl.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>

/* ------------------------------------------------------------------ helpers */

static void put_be16(unsigned char *p, unsigned v) {
    p[0] = (unsigned char)(v >> 8);
    p[1] = (unsigned char)v;
}

static void put_be32(unsigned char *p, unsigned long v) {
    p[0] = (unsigned char)(v >> 24);
    p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);
    p[3] = (unsigned char)v;
}

static void put_be64(unsigned char *p, unsigned long long v) {
    put_be32(p, (unsigned long)(v >> 32));
    put_be32(p + 4, (unsigned long)v);
}

/* HFSPlusExtentDescriptor: startBlock, blockCount, both big endian. */
static void put_extent(unsigned char *p, unsigned long start, unsigned long count) {
    put_be32(p, start);
    put_be32(p + 4, count);
}

/* --------------------------------------------------------------- constants */

#define VOLUME_HEADER_OFF   1024u
#define BLOCK_SIZE          4096u      /* allocation block, 4 KiB */
#define NODE_SIZE           4096u      /* B-tree node */
#define NODE_DESC_SIZE      14u
#define BTREE_HEADER_OFF    14u        /* inside the node, after the descriptor */

/* The first allocation block holds the boot blocks, the volume header and the
 * B-tree header nodes; the rest of the volume is free space. */
#define META_BLOCKS         4u

/* -------------------------------------------------------------- the volume */

static unsigned char node[NODE_SIZE];

/* A header node: kind 1, height 0, three records (header, user, map). */
static void build_header_node(unsigned long root_node, unsigned long leaf_records,
                              unsigned long total_nodes) {
    unsigned char *h;
    memset(node, 0, sizeof node);
    put_be32(node + 0, 0);
    put_be32(node + 4, 0);
    node[8] = 1;                              /* kind: header */
    node[9] = 0;                              /* height */
    put_be16(node + 10, 3);                   /* numRecords: header, user, map */
    put_be16(node + 12, 0);

    /* Record 0: BTHeaderRec. */
    h = node + NODE_DESC_SIZE;
    put_be16(h + 0, 1);                       /* treeDepth */
    put_be32(h + 2, root_node);               /* rootNode */
    put_be32(h + 6, leaf_records);            /* leafRecords */
    put_be32(h + 10, 1);                      /* firstLeafNode */
    put_be32(h + 14, 1);                      /* lastLeafNode */
    put_be16(h + 18, NODE_SIZE);              /* nodeSize */
    put_be16(h + 20, 0);                      /* maxKeyLength: 0 for the catalog */
    put_be32(h + 22, total_nodes);            /* totalNodes */
    put_be32(h + 26, 0);                      /* freeNodes */
    put_be16(h + 30, 0);                      /* reserved */
    put_be32(h + 32, 0);                      /* clumpSize */
    h[36] = 0;                                /* btreeType: 0, header node */
    h[37] = 0;                                /* keyCompareType: 0, case folding */
    put_be32(h + 38, 0);                      /* attributes */
    put_be32(h + 42, 0);                      /* reserved3[0] */
    put_be32(h + 46, 0);                      /* reserved3[1] */
    put_be32(h + 50, 0);                      /* reserved3[2] */
    put_be32(h + 54, 0);                      /* reserved3[3] */
}

/* HFSPlusForkData: logicalSize, clumpSize, totalBlocks, then eight extents.
 * An empty fork is all zeros, which is what the attributes and startup forks
 * are on a volume with no files. */
static void put_fork(unsigned char *p, unsigned long start, unsigned long count) {
    put_be64(p + 0, 0);                        /* logicalSize */
    put_be32(p + 8, 0);                        /* clumpSize */
    put_be32(p + 12, count);                   /* totalBlocks */
    put_extent(p + 16, start, count);          /* extent[0] */
    /* extent[1..7] stay zero: one extent is all these files need. */
}

/* ------------------------------------------------------------ volume header */

static void build_volume_header(unsigned char *vh, unsigned long long blocks,
                                unsigned long catalog_start, unsigned long catalog_count,
                                unsigned long extents_start, unsigned long extents_count,
                                unsigned long alloc_start, unsigned long alloc_count,
                                unsigned long total_nodes, unsigned long free_blocks) {
    memset(vh, 0, 512);
    put_be16(vh + 0, 0x482B);                  /* signature 'H+' */
    put_be16(vh + 2, 4);                       /* version 4: HFS Plus */
    put_be32(vh + 4, 0);                       /* attributes */
    put_be32(vh + 8, 0);                       /* lastMountedVersion */

    /* Allocation block size. */
    put_be32(vh + 40, BLOCK_SIZE);

    /* totalBlocks and freeBlocks, in allocation blocks. */
    put_be32(vh + 44, (unsigned long)blocks);
    put_be32(vh + 48, free_blocks);

    /* nextAllocation, nextCatalogID. */
    put_be32(vh + 52, META_BLOCKS);
    put_be32(vh + 56, 16);

    /* writeCount, encodingsBitmap (low half; the high half stays zero). */
    put_be32(vh + 60, 0);
    put_be64(vh + 64, 1);                      /* encodingsBitmap: Mac Roman */

    /* finderInfo[8]: nothing set, a blank volume. */

    /* The five forks, 80 bytes each, from offset 112:
     *
     *   offset  fork
     *   112     allocationFile   (the bitmap of used blocks)
     *   192     extentsFile
     *   272     catalogFile
     *   352     attributesFile
     *   432     startupFile
     *
     * HFSPlusForkData is logicalSize (8), clumpSize (4), totalBlocks (4) and
     * eight extents (8 bytes each), so the extents start 16 bytes into a fork
     * and the next fork starts 80 bytes after the previous one. Writing a fork
     * at 128 instead of 112 + 16 puts it 16 bytes late -- which is exactly the
     * shift the host test caught: the catalog's start block read as 3.
     */
    put_fork(vh + 112, alloc_start, alloc_count);
    put_fork(vh + 192, extents_start, extents_count);
    put_fork(vh + 272, catalog_start, catalog_count);
    put_fork(vh + 352, 0, 0);                  /* attributesFile: empty */
    put_fork(vh + 432, 0, 0);                  /* startupFile: empty */

    (void)total_nodes;
}

/* --------------------------------------------------------------- the writer */

static int write_at(int fd, unsigned long long off, const void *buf, size_t len) {
    if (lseek(fd, (long long)off, SEEK_SET) < 0)
        return -1;
    return write(fd, buf, len) == (long)len ? 0 : -1;
}

int make_hfs(const char *path, unsigned long long megabytes) {
    int fd;
    unsigned long long bytes = megabytes * 1024ull * 1024ull;
    unsigned long long blocks = bytes / BLOCK_SIZE;
    unsigned char vh[512];
    unsigned long catalog_start, catalog_count, extents_start, extents_count,
                  alloc_start, alloc_count;
    unsigned long total_nodes;

    if (blocks < 32)
        return -1;                             /* too small to be a volume */

    fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0)
        return -1;

    /* Give the file its size. A hole reads as zeros, which is what we want for
     * every block we do not write. */
    if (lseek(fd, (long long)bytes - 1, SEEK_SET) < 0 || write(fd, "", 1) != 1)
        return -1;

    /* Block 0: boot blocks, volume header at 1024. */
    memset(vh, 0, sizeof vh);

    /* The B-trees live in the first allocation blocks: catalog at block 1,
     * extents at block 2, allocation bitmap at block 3. */
    catalog_start = 1;
    catalog_count = 1;
    extents_start = 2;
    extents_count = 1;
    alloc_start = 3;
    alloc_count = 1;
    total_nodes = 1;

    build_volume_header(vh, blocks, catalog_start, catalog_count, extents_start,
                        extents_count, alloc_start, alloc_count, total_nodes,
                        blocks - META_BLOCKS);

    if (write_at(fd, VOLUME_HEADER_OFF, vh, sizeof vh) < 0)
        return -1;

    /* The catalog header node at block 1. */
    build_header_node(1, 0, total_nodes);
    if (write_at(fd, (unsigned long long)catalog_start * BLOCK_SIZE, node,
                 NODE_SIZE) < 0)
        return -1;

    /* The extents header node at block 2. */
    build_header_node(1, 0, total_nodes);
    if (write_at(fd, (unsigned long long)extents_start * BLOCK_SIZE, node,
                 NODE_SIZE) < 0)
        return -1;

    /* The allocation bitmap at block 3: the first META_BLOCKS bits set. */
    memset(node, 0, sizeof node);
    node[0] = 0xF0;                            /* blocks 0..3 used */
    if (write_at(fd, (unsigned long long)alloc_start * BLOCK_SIZE, node,
                 NODE_SIZE) < 0)
        return -1;

    close(fd);
    return 0;
}

/* Write a message to stderr, ignoring a failure the way the shell does: there is
 * nowhere left to report it, and warn_unused_result must not be silenced with a
 * cast that hides a real error on the file writes below. */
static void complain(const char *msg, size_t len) {
    if (write(2, msg, len) < 0)
        return;
}

/* Standalone: make_hfs <image> <size in MiB> */
int main(int argc, char **argv) {
    unsigned long long mb;
    if (argc != 3) {
        static const char usage[] = "usage: make_hfs <image> <size_mb>\n";
        complain(usage, sizeof usage - 1);
        return 1;
    }
    mb = 0;
    for (const char *p = argv[2]; *p >= '0' && *p <= '9'; p++)
        mb = mb * 10 + (unsigned long long)(*p - '0');
    if (mb == 0) {
        static const char bad[] = "size must be a positive number of MiB\n";
        complain(bad, sizeof bad - 1);
        return 1;
    }
    if (make_hfs(argv[1], mb) != 0) {
        static const char err[] = "make_hfs: could not write the volume\n";
        complain(err, sizeof err - 1);
        return 1;
    }
    return 0;
}
