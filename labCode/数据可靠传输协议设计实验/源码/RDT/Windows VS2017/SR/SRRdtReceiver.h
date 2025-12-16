#ifndef SR_RDT_RECEIVER_H
#define SR_RDT_RECEIVER_H
#include "RdtReceiver.h"
#include <deque>


struct rcvPacket {
	bool flag;          //true表示该位置已有packet
	Packet winPacket;
};
class SRRdtReceiver :public RdtReceiver
{
private:
	int expectSequenceNumberRcvd;	//期待收到的下一个报文序号
	int base;                       //接收方窗口的base号
	int winSize;                    //接收方窗口大小
	int seqLen;                     //接收方序号长度
	deque<rcvPacket> packetWindow;  //接收方的packet队列
	Packet lastAckPkt;				//上次发送的确认报文

public:
	SRRdtReceiver();
	virtual ~SRRdtReceiver();

public:
	void receive(const Packet& packet);	//接收报文，将被NetworkService调用
};


#endif