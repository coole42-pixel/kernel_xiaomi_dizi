// SPDX-License-Identifier: GPL-2.0-or-later

#define KMSG_COMPONENT "zram_wb"
#define pr_fmt(fmt) KMSG_COMPONENT ": " fmt

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/kthread.h>
#include <linux/wait.h>
#include <linux/slab.h>
#include <linux/blkdev.h>

#include "zram_wb.h"

static struct task_struct *wb_thread;
static DECLARE_WAIT_QUEUE_HEAD(wb_wq);
static struct zram_wb_request_list wb_req_list;

unsigned long alloc_block_bdev(struct zram *zram)
{
	unsigned long blk_idx = 1;
retry:
	/* skip 0 bit to confuse zram.handle = 0 */
	blk_idx = find_next_zero_bit(zram->bitmap, zram->nr_pages, blk_idx);
	if (blk_idx == zram->nr_pages)
		return 0;

	if (test_and_set_bit(blk_idx, zram->bitmap))
		goto retry;

	atomic64_inc(&zram->stats.bd_count);
	return blk_idx;
}

void free_block_bdev(struct zram *zram, unsigned long blk_idx)
{
	int was_set;

	was_set = test_and_clear_bit(blk_idx, zram->bitmap);
	WARN_ON_ONCE(!was_set);
	atomic64_dec(&zram->stats.bd_count);
}

static void refund_wb_limit(struct zram *zram, bool reserved_limit)
{
	if (!reserved_limit)
		return;

	spin_lock(&zram->wb_limit_lock);
	if (zram->wb_limit_enable)
		zram->bd_wb_limit += 1UL << (PAGE_SHIFT - 12);
	spin_unlock(&zram->wb_limit_lock);
}

static void complete_wb_request(struct zram_wb_request *req)
{
	struct zram *zram = req->zram;
	struct zram_wb_ctx *ctx = req->ctx;
	unsigned long index = req->index;
	unsigned long blk_idx = req->blk_idx;
	struct bio *bio = req->bio;

	if (bio->bi_status) {
		atomic_cmpxchg(&ctx->last_err, 0,
			       blk_status_to_errno(bio->bi_status));
		zram_slot_lock(zram, index);
		zram_clear_flag(zram, index, ZRAM_UNDER_WB);
		zram_clear_flag(zram, index, ZRAM_IDLE);
		zram_slot_unlock(zram, index);
		free_block_bdev(zram, blk_idx);
		refund_wb_limit(zram, req->reserved_limit);
		goto end;
	}

	atomic64_inc(&zram->stats.bd_writes);
	/*
	 * We released zram_slot_lock so need to check if the slot was
	 * changed. If there is freeing for the slot, we can catch it
	 * easily by zram_allocated.
	 * A subtle case is the slot is freed/reallocated/marked as
	 * ZRAM_IDLE again. To close the race, idle_store doesn't
	 * mark ZRAM_IDLE once it found the slot was ZRAM_UNDER_WB.
	 * Thus, we could close the race by checking ZRAM_IDLE bit.
	 */
	zram_slot_lock(zram, index);
	if (!zram_allocated(zram, index) ||
	    !zram_test_flag(zram, index, ZRAM_IDLE)) {
		zram_clear_flag(zram, index, ZRAM_UNDER_WB);
		zram_clear_flag(zram, index, ZRAM_IDLE);
		zram_slot_unlock(zram, index);
		free_block_bdev(zram, blk_idx);
		refund_wb_limit(zram, req->reserved_limit);
		goto end;
	}

	zram_free_page(zram, index);
	zram_clear_flag(zram, index, ZRAM_UNDER_WB);
	zram_set_flag(zram, index, ZRAM_WB);
	zram_set_element(zram, index, blk_idx);
	atomic64_inc(&zram->stats.pages_stored);
	zram_slot_unlock(zram, index);

end:
	free_wb_request(req);
	up(&ctx->inflight_sem);
	if (atomic_dec_and_test(&ctx->in_flight))
		complete(&ctx->all_done);
}

static void enqueue_wb_request(struct zram_wb_request_list *req_list,
			       struct zram_wb_request *req)
{
	/*
	 * The enqueue path comes from softirq context:
	 * blk_done_softirq -> bio_endio -> zram_writeback_end_io
	 * Use spin_lock_bh for locking.
	 */
	spin_lock_bh(&req_list->lock);
	list_add_tail(&req->node, &req_list->head);
	req_list->count++;
	spin_unlock_bh(&req_list->lock);
}

static struct zram_wb_request *dequeue_wb_request(
	struct zram_wb_request_list *req_list)
{
	struct zram_wb_request *req = NULL;

	spin_lock_bh(&req_list->lock);
	if (!list_empty(&req_list->head)) {
		req = list_first_entry(&req_list->head,
				       struct zram_wb_request,
				       node);
		list_del(&req->node);
		req_list->count--;
	}
	spin_unlock_bh(&req_list->lock);

	return req;
}

static void destroy_wb_request_list(struct zram_wb_request_list *req_list)
{
	struct zram_wb_request *req;

	while ((req = dequeue_wb_request(req_list)) != NULL)
		complete_wb_request(req);
}

static bool wb_ready_to_run(void)
{
	int count;

	spin_lock_bh(&wb_req_list.lock);
	count = wb_req_list.count;
	spin_unlock_bh(&wb_req_list.lock);

	return count > 0;
}

static int wb_thread_func(void *data)
{
	while (!kthread_should_stop()) {
		wait_event(wb_wq, wb_ready_to_run() || kthread_should_stop());

		while (1) {
			struct zram_wb_request *req;

			req = dequeue_wb_request(&wb_req_list);
			if (!req)
				break;
			complete_wb_request(req);
		}
	}
	return 0;
}

static void zram_writeback_end_io(struct bio *bio)
{
	struct zram_wb_request *req =
		(struct zram_wb_request *)bio->bi_private;

	enqueue_wb_request(&wb_req_list, req);
	wake_up(&wb_wq);
}

struct zram_wb_request *alloc_wb_request(struct zram *zram,
					 struct zram_wb_ctx *ctx,
					 unsigned long index,
					 unsigned long blk_idx,
					 bool reserved_limit)
{
	struct zram_wb_request *req;
	struct page *page;
	struct bio *bio;
	int err = 0;

	page = alloc_page(GFP_NOIO | __GFP_NOWARN);
	if (!page)
		return ERR_PTR(-ENOMEM);

	bio = bio_alloc(zram->bdev, 1, REQ_OP_WRITE, GFP_NOIO | __GFP_NOWARN);
	if (!bio) {
		err = -ENOMEM;
		goto out_free_page;
	}

	req = kmalloc(sizeof(struct zram_wb_request), GFP_NOIO | __GFP_NOWARN);
	if (!req) {
		err = -ENOMEM;
		goto out_free_bio;
	}
	req->zram = zram;
	req->ctx = ctx;
	req->index = index;
	req->blk_idx = blk_idx;
	req->reserved_limit = reserved_limit;
	req->bio = bio;

	bio->bi_iter.bi_sector = blk_idx * (PAGE_SIZE >> 9);
	__bio_add_page(bio, page, PAGE_SIZE, 0);
	bio->bi_private = req;
	bio->bi_end_io = zram_writeback_end_io;
	return req;

out_free_bio:
	bio_put(bio);
out_free_page:
	__free_page(page);
	return ERR_PTR(err);
}

void free_wb_request(struct zram_wb_request *req)
{
	struct bio *bio = req->bio;
	struct page *page = bio_first_page_all(bio);

	__free_page(page);
	bio_put(bio);
	kfree(req);
}

int setup_zram_writeback(void)
{
	spin_lock_init(&wb_req_list.lock);
	INIT_LIST_HEAD(&wb_req_list.head);
	wb_req_list.count = 0;

	wb_thread = kthread_run(wb_thread_func, NULL, "zram_wb_thread");
	if (IS_ERR(wb_thread)) {
		int err = PTR_ERR(wb_thread);

		wb_thread = NULL;
		pr_err("Unable to create zram_wb_thread: %d\n", err);
		return err;
	}
	return 0;
}

void destroy_zram_writeback(void)
{
	if (wb_thread) {
		kthread_stop(wb_thread);
		wb_thread = NULL;
	}
	destroy_wb_request_list(&wb_req_list);
}
