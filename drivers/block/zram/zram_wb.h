/* SPDX-License-Identifier: GPL-2.0-or-later */

#ifndef _ZRAM_WRITEBACK_H_
#define _ZRAM_WRITEBACK_H_

#include <linux/bio.h>
#include <linux/completion.h>
#include <linux/semaphore.h>
#include <linux/types.h>
#include "zram_drv.h"

#define ZRAM_WB_MAX_IN_FLIGHT	64

struct zram_wb_ctx {
	struct completion	all_done;
	atomic_t		in_flight;
	atomic_t		last_err;
	struct semaphore	inflight_sem;
};

struct zram_wb_request {
	struct zram		*zram;
	struct zram_wb_ctx	*ctx;
	unsigned long		index;
	unsigned long		blk_idx;
	bool			reserved_limit;
	struct bio		*bio;
	struct list_head	node;
};

struct zram_wb_request_list {
	struct list_head	head;
	int			count;
	spinlock_t		lock;
};

#if IS_ENABLED(CONFIG_ZRAM_WRITEBACK)
unsigned long alloc_block_bdev(struct zram *zram);
void free_block_bdev(struct zram *zram, unsigned long blk_idx);
int setup_zram_writeback(void);
void destroy_zram_writeback(void);
struct zram_wb_request *alloc_wb_request(struct zram *zram,
					 struct zram_wb_ctx *ctx,
					 unsigned long index,
					 unsigned long blk_idx,
					 bool reserved_limit);
void free_wb_request(struct zram_wb_request *req);
#else
static inline unsigned long alloc_block_bdev(struct zram *zram) { return 0; }
static inline void free_block_bdev(struct zram *zram, unsigned long blk_idx) {}
static inline int setup_zram_writeback(void) { return 0; }
static inline void destroy_zram_writeback(void) {}
#endif

#endif /* _ZRAM_WRITEBACK_H_ */
