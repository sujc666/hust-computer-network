#include "stdafx.h"
#include "Global.h"
#include "GBNRdtReceiver.h"
#include <cstring>

// =============================
// GBNRdtReceiver 构造函数
// seqBits: 序号位数
// =============================
GBNRdtReceiver::GBNRdtReceiver(int seqBits)
    : expectSeqNum(0), seqNumBits(seqBits) {
    lastAckPkt.acknum = -1; // 初始状态下确认号为-1
    lastAckPkt.seqnum = -1; 
    lastAckPkt.checksum = 0;
    for (int i = 0; i < Configuration::PAYLOAD_SIZE; i++) {
        lastAckPkt.payload[i] = '.';
    }
    lastAckPkt.checksum = pUtils->calculateCheckSum(lastAckPkt);
}

// 析构函数
GBNRdtReceiver::~GBNRdtReceiver() {}

// 接收数据包的处理逻辑
void GBNRdtReceiver::receive(const Packet &packet) {
    int checkSum = pUtils->calculateCheckSum(packet);
    // 校验和正确且为期望序号
    if (checkSum == packet.checksum && packet.seqnum == expectSeqNum) {
        // 正确收到按序包
        pUtils->printPacket("GBN接收方正确收到报文", packet);
        Message msg;
        memcpy(msg.data, packet.payload, sizeof(packet.payload));
        pns->delivertoAppLayer(RECEIVER, msg);
        // 发送确认（acknum为当前收到的包的序号）
        lastAckPkt.acknum = expectSeqNum;
        lastAckPkt.checksum = pUtils->calculateCheckSum(lastAckPkt);
        pUtils->printPacket("GBN接收方发送确认", lastAckPkt);
        pns->sendToNetworkLayer(SENDER, lastAckPkt);
        // 更新期望序号
        expectSeqNum = (expectSeqNum + 1) % (1 << seqNumBits);
    } else {
        // 校验错误或不是期望序号，重发上次确认
        if (checkSum != packet.checksum) {
            pUtils->printPacket("GBN接收方收到报文校验错误", packet);
        } else {
            pUtils->printPacket("GBN接收方收到非期望序号报文", packet);
        }
        pUtils->printPacket("GBN接收方重发上次确认", lastAckPkt);
        pns->sendToNetworkLayer(SENDER, lastAckPkt);
    }
}
