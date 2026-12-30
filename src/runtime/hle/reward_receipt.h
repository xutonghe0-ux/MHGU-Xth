#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { REWARD_RECEIPT_CAPACITY = 70, REWARD_RECEIPT_TALISMAN = UINT16_MAX };
typedef struct { uint16_t id; uint32_t quantity; } RewardReceiptItem;
typedef struct {
    unsigned count;
    RewardReceiptItem items[REWARD_RECEIPT_CAPACITY];
} RewardReceipt;
void reward_receipt_record(RewardReceipt *,uint32_t before,uint32_t after);
void reward_receipt_publish(RewardReceipt *);
unsigned reward_receipt_snapshot(RewardReceipt *);
uint32_t reward_trade_slot(unsigned x,unsigned y);
#ifdef __cplusplus
}
#endif
