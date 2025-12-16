#ifndef GBN_RDT_SENDER_H
#define GBN_RDT_SENDER_H
#include "RdtSender.h"
#include <queue>
#include <vector>

// =============================
// GBNRdtSender
// 基于GBN（Go-Back-N）协议的发送方实现
// 支持窗口机制，累计确认，超时重传
// 可指定序号位数和窗口大小
// =============================
class GBNRdtSender : public RdtSender {
private:
    int base; // 窗口基序号，窗口内最早未被确认的包的序号
    int nextSeqNum; // 下一个可用的发送序号
    int windowSize; // 窗口大小
    int seqNumBits; // 报文序号的二进制位数
    std::vector<Packet> pktBuffer; // 缓存窗口内已发送但未确认的包
    std::queue<Message> msgBuffer; // 超出窗口的待发送消息
    bool waitingState; // 是否处于等待Ack状态（GBN中可不使用）

public:
    // 构造函数，指定序号位数和窗口大小
    GBNRdtSender(int seqBits = 3, int winSize = 4);
    virtual ~GBNRdtSender();

    // 获取等待状态（窗口未满则可发送）
    bool getWaitingState();
    // 发送应用层下来的Message
    bool send(const Message &message);
    // 接收方收到Ack后的处理
    void receive(const Packet &ackPkt);
    // 超时处理函数，重传窗口内所有未确认包
    void timeoutHandler(int seqNum);
};

#endif
