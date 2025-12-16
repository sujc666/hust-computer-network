#ifndef GBN_RDT_RECEIVER_H
#define GBN_RDT_RECEIVER_H
#include "RdtReceiver.h"

// =============================
// GBNRdtReceiver
// 基于GBN（Go-Back-N）协议的接收方实现
// 只接收按序到达的数据包，丢弃乱序包
// 只对最后一个按序到达的数据包进行确认
// =============================
class GBNRdtReceiver : public RdtReceiver {
private:
    int expectSeqNum; // 期望收到的下一个包的序号
    int seqNumBits;   // 报文序号的二进制位数
    Packet lastAckPkt; // 上次发送的确认包（用于重发）

public:
    // 构造函数，指定序号位数
    GBNRdtReceiver(int seqBits = 3);
    virtual ~GBNRdtReceiver();

    // 接收数据包的处理逻辑
    void receive(const Packet &packet);
};

#endif
