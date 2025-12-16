#include "stdafx.h"
#include "Global.h"
#include "GBNRdtSender.h"
#include <cstring>

// =============================
// GBNRdtSender 构造函数
// seqBits: 序号位数，winSize: 窗口大小
// =============================
GBNRdtSender::GBNRdtSender(int seqBits, int winSize)
    : base(0), nextSeqNum(0), windowSize(winSize), seqNumBits(seqBits), waitingState(false) {
    pktBuffer.resize(1 << seqNumBits); // 环形缓冲区，大小为序号空间
}

// 析构函数
GBNRdtSender::~GBNRdtSender() {}

// 获取等待状态（窗口未满即可发送）
bool GBNRdtSender::getWaitingState() {
    // 只要窗口未满就不是等待状态
    return ((nextSeqNum - base + (1 << seqNumBits)) % (1 << seqNumBits)) >= windowSize;
}

// 发送应用层下来的Message
bool GBNRdtSender::send(const Message &message) {
    // 判断窗口是否已满
    if (((nextSeqNum - base + (1 << seqNumBits)) % (1 << seqNumBits)) >= windowSize) {
        // 窗口已满，缓存消息
        msgBuffer.push(message);
        return false;
    }
    // 构造数据包
    Packet pkt;
    pkt.seqnum = nextSeqNum;
    pkt.acknum = -1; // 忽略
    memcpy(pkt.payload, message.data, sizeof(message.data));
    pkt.checksum = 0;
    pkt.checksum = pUtils->calculateCheckSum(pkt);
    pktBuffer[nextSeqNum] = pkt;
    // 发送数据包
    pUtils->printPacket("GBN发送方发送报文", pkt);
    pns->sendToNetworkLayer(RECEIVER, pkt);
    // 启动定时器（只对base包启动）
    if (base == nextSeqNum) {
        pns->startTimer(SENDER, Configuration::TIME_OUT, pkt.seqnum);
    }
    // 更新下一个序号
    nextSeqNum = (nextSeqNum + 1) % (1 << seqNumBits);
    return true;
}

// 接收方收到Ack后的处理
void GBNRdtSender::receive(const Packet &ackPkt) {
    int checkSum = pUtils->calculateCheckSum(ackPkt);
    if (checkSum == ackPkt.checksum && ackPkt.acknum >= 0) {
        // 判断ack是否在当前窗口内
        int ack = ackPkt.acknum;
        int winSize = windowSize;
        int seqSpace = 1 << seqNumBits;
        // 判断ack是否有效（在[base, nextSeqNum)区间内，考虑回绕）
        if (((base <= ack && ack < nextSeqNum) ||
            (base > nextSeqNum && (ack >= base || ack < nextSeqNum)))) {
            base = (ack + 1) % seqSpace;
            pns->stopTimer(SENDER, ackPkt.acknum);
            if (base != nextSeqNum) {
                pns->startTimer(SENDER, Configuration::TIME_OUT, pktBuffer[base].seqnum);
            }
            // 发送缓存区消息
            while (!msgBuffer.empty() && ((nextSeqNum - base + seqSpace) % seqSpace) < windowSize) {
                Message msg = msgBuffer.front();
                msgBuffer.pop();
                send(msg);
            }
        }
    }
}

// 超时处理函数，重传窗口内所有未确认包
void GBNRdtSender::timeoutHandler(int seqNum) {
    // 超时重传窗口内所有未确认包
    int seq = base;
    int seqSpace = 1 << seqNumBits;
    while (seq != nextSeqNum) {
        pUtils->printPacket("GBN发送方超时，重传窗口内所有包", pktBuffer[seq]);
        pns->sendToNetworkLayer(RECEIVER, pktBuffer[seq]);
        seq = (seq + 1) % seqSpace;
    }
    // 重启定时器
    if (base != nextSeqNum) {
        pns->startTimer(SENDER, Configuration::TIME_OUT, pktBuffer[base].seqnum);
    }
}
