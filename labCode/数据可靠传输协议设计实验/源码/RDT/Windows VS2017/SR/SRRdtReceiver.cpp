#include "stdafx.h"
#include "Global.h"
#include "SRRdtReceiver.h"

SRRdtReceiver::SRRdtReceiver() :expectSequenceNumberRcvd(0), base(0), winSize(4), seqLen(8) {
	lastAckPkt.acknum = -1; //初始状态下，上次发送的确认包的确认序号为-1，使得当第一个接受的数据包出错时该确认报文的确认号为-1
	lastAckPkt.checksum = 0;
	lastAckPkt.seqnum = -1;	//忽略该字段
	for (int i = 0; i < Configuration::PAYLOAD_SIZE; i++) {
		lastAckPkt.payload[i] = '.';
	}
	lastAckPkt.checksum = pUtils->calculateCheckSum(lastAckPkt);

	for (int i = 0; i < winSize; i++) {
		rcvPacket blankPacket;
		blankPacket.flag = false;
		blankPacket.winPacket.seqnum = -1;
		packetWindow.push_back(blankPacket);
	}
}


SRRdtReceiver::~SRRdtReceiver() {
}


void SRRdtReceiver::receive(const Packet& packet) {
	int checkSum = pUtils->calculateCheckSum(packet);
	int offPosition = (packet.seqnum - this->base + this->seqLen) % this->seqLen;

	if (checkSum == packet.checksum && offPosition < this->winSize && packetWindow.at(offPosition).flag == false) { //检查校验和以及序号是否是接收方期待的
		packetWindow.at(offPosition).flag = true; //接收到该位置的报文
		packetWindow.at(offPosition).winPacket = packet;

		std::cout << "接收方窗口: [";
		for (int i = 0; i < packetWindow.size(); i++) {
			if (packetWindow.at(i).flag == true) { //如果该packet已被确认
				std::cout << (this->base + i) % this->seqLen << "ACKed ";
			}
			else {
				std::cout << (this->base + i) % this->seqLen << "notACKed ";
			}
		}
		std::cout << "]" << std::endl;
		pUtils->printPacket("接收方正确收到发送方的报文", packet);

		while (packetWindow.front().flag == true) { //滑动接收方窗口到未确认的位置
			Message msg;
			memcpy(msg.data, packetWindow.front().winPacket.payload, sizeof(packetWindow.front().winPacket.payload));
			pns->delivertoAppLayer(RECEIVER, msg); //将已确认过的连续的packet传递到上层
			this->base = (this->base + 1) % this->seqLen;

			rcvPacket blankPacket;
			blankPacket.flag = false;
			blankPacket.winPacket.seqnum = -1;
			packetWindow.pop_front();
			packetWindow.push_back(blankPacket); //接收方窗口向右滑动一格
		}

		std::cout << "接收方窗口: [";
		for (int i = 0; i < packetWindow.size(); i++) {
			if (packetWindow.at(i).flag == true) { //如果该packet已被确认
				std::cout << (this->base + i) % this->seqLen << "ACKed ";
			}
			else {
				std::cout << (this->base + i) % this->seqLen << "notACKed ";
			}
		}
		std::cout << "]" << std::endl;

		lastAckPkt.acknum = packet.seqnum; //接收方返回的ack等于收到的报文序号
		lastAckPkt.checksum = pUtils->calculateCheckSum(lastAckPkt);
		pUtils->printPacket("接收方发送确认报文", lastAckPkt);
		pns->sendToNetworkLayer(SENDER, lastAckPkt); //调用模拟网络环境的sendToNetworkLayer，通过网络层发送确认报文到对方
	}
	else if (checkSum != packet.checksum) {
		pUtils->printPacket("报文损失", packet);
	}
	else {
		pUtils->printPacket("不是接收方期待的报文", packet);
		lastAckPkt.acknum = packet.seqnum; //确认序号等于收到的报文序号
		lastAckPkt.checksum = pUtils->calculateCheckSum(lastAckPkt);
		pUtils->printPacket("接收方重新发送上次的确认报文", lastAckPkt);
		pns->sendToNetworkLayer(SENDER, lastAckPkt);	//调用模拟网络环境的sendToNetworkLayer，通过网络层发送已确认报文的ACK
	}
}