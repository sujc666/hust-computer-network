#ifndef STOP_WAIT_RDT_SENDER_H
#define STOP_WAIT_RDT_SENDER_H
#include "RdtSender.h"
#include <deque>

struct waitPacket {
	bool flag;          //在原有的Packet类的基础上，增加一个标志位flag，用于标志该Packet是否已经被Acked
	Packet winPacket;
};


class SRRdtSender :public RdtSender
{
private:
	int expectSequenceNumberSend;	//下一个发送序号
	int base;                       //发送方窗口的基序号
	int winSize;                    //窗口大小
	int seqLen;                     //序号长度
	bool waitingState;				//是否处于等待Ack的状态
	deque<waitPacket> packetWindow; //报文段在发送方窗口的队列
	Packet packetWaitingAck;		//已发送未确认的包

public:
	bool getWaitingState();
	bool send(const Message& message);			//发送应用层下来的Message，由NetworkServiceSimulator调用,如果发送方成功地将Message发送到网络层，返回true;如果因为发送方处于等待正确确认状态而拒绝发送Message，则返回false
	void receive(const Packet& ackPkt);			//接受确认Ack，将被NetworkServiceSimulator调用	
	void timeoutHandler(int seqNum);			//Timeout handler，将被NetworkServiceSimulator调用

public:
	SRRdtSender();
	virtual ~SRRdtSender();
};


#endif
