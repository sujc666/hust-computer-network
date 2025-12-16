#include "stdafx.h"
#include "Global.h"
#include "SRRdtSender.h"


SRRdtSender::SRRdtSender() :expectSequenceNumberSend(0), base(0), winSize(4), seqLen(8), waitingState(false) {
}


SRRdtSender::~SRRdtSender() {
}



bool SRRdtSender::getWaitingState() {
	if (packetWindow.size() >= winSize) { //如果发送方窗口满，则处于等待确认状态
		this->waitingState = true;
	}
	else {
		this->waitingState = false;
	}
	return this->waitingState;
}


bool SRRdtSender::send(const Message& message) {
	if (this->getWaitingState() == true) { //发送窗口满，不能发送应用层来的message
		return false;
	}

	this->packetWaitingAck.acknum = -1; //忽略该字段
	this->packetWaitingAck.seqnum = this->expectSequenceNumberSend;
	this->packetWaitingAck.checksum = 0;
	memcpy(this->packetWaitingAck.payload, message.data, sizeof(message.data));
	this->packetWaitingAck.checksum = pUtils->calculateCheckSum(this->packetWaitingAck);

	waitPacket tempPacket;
	tempPacket.flag = false; //对应已发送但还未确认的packet还未收到接收方发送的确认ack
	tempPacket.winPacket = packetWaitingAck;
	packetWindow.push_back(tempPacket); //将发送且待确认的包加入窗口队列
	pUtils->printPacket("发送方发送报文", this->packetWaitingAck);

	pns->startTimer(SENDER, Configuration::TIME_OUT, this->expectSequenceNumberSend); //启动对应packet的计时器

	pns->sendToNetworkLayer(RECEIVER, this->packetWaitingAck); //调用模拟网络环境的sendToNetworkLayer，通过网络层发送到对方

	this->expectSequenceNumberSend = (this->expectSequenceNumberSend + 1) % this->seqLen; //更新为下一个待发送packet的序号，发送序号在0~7之间进行切换

	return true;
}

void SRRdtSender::receive(const Packet& ackPkt) {
	int checkSum = pUtils->calculateCheckSum(ackPkt);
	int offPosition = (ackPkt.acknum - this->base + this->seqLen) % this->seqLen;

	if (checkSum == ackPkt.checksum && offPosition < packetWindow.size() && packetWindow.at(offPosition).flag == false) { //判断校验和是否正确，acknum是否在报文段队列中，以及对应位置的packet是否已经确认发送
		packetWindow.at(offPosition).flag = true; //设置flag，说明对应packet收到接收方发送的确认ack
		pns->stopTimer(SENDER, ackPkt.acknum); //关闭对应packet的计时器

		std::cout << "发送方窗口: [";
		for (int i = 0; i < this->winSize; i++) {
			if (i < packetWindow.size()) {
				if (packetWindow.at(i).flag == true) {
					std::cout << (this->base + i) % this->seqLen << "ACKed ";
				}
				else {
					std::cout << (this->base + i) % this->seqLen << "notACKed ";
				}
			}
			else {
				std::cout << (this->base + i) % this->seqLen << " ";
			}
		}
		std::cout << "]" << std::endl;
		pUtils->printPacket("发送方正确收到确认", ackPkt);

		while (packetWindow.size() != 0 && packetWindow.front().flag == true) { //滑动窗口到没有ack的位置
			packetWindow.pop_front();
			this->base = (this->base + 1) % this->seqLen;
		}

		std::cout << "发送方窗口: [";
		for (int i = 0; i < this->winSize; i++) {
			if (i < packetWindow.size()) {
				if (packetWindow.at(i).flag == true) {
					std::cout << (this->base + i) % this->seqLen << "ACKed ";
				}
				else {
					std::cout << (this->base + i) % this->seqLen << "notACKed ";
				}
			}
			else {
				std::cout << (this->base + i) % this->seqLen << " ";
			}
		}
		std::cout << "]" << std::endl;
	}
	else if (checkSum != ackPkt.checksum) { //校验和不正确
		pUtils->printPacket("发送方没有正确收到确认", ackPkt);
	}
	else { //该报文段的ACK之前已经正确接收
		pUtils->printPacket("发送方已经确认过该报文段被正确接收", ackPkt);
	}
}


void SRRdtSender::timeoutHandler(int seqNum) {
	int offPosition = (seqNum - this->base + this->seqLen) % this->seqLen;

	pns->stopTimer(SENDER, seqNum);                           //首先关闭定时器
	pns->startTimer(SENDER, Configuration::TIME_OUT, seqNum); //重新启动发送方定时器

	pns->sendToNetworkLayer(RECEIVER, packetWindow.at(offPosition).winPacket);
	pUtils->printPacket("超时，SR重发上次发送的报文", packetWindow.at(offPosition).winPacket);
}