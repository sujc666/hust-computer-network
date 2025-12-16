#ifndef TCP_RDT_SENDER_H
#define TCP_RDT_SENDER_H
#include "RdtSender.h"
#include <deque>

class TCPRdtSender :public RdtSender {

private:
	int expectSequenceNumberSend;	//下一个发送序号
	int base;                       //发送方窗口基序号
	int winSize;                    //窗口大小
	int seqLen;                     //发送方窗口序号长度
	int plusACKNum;                 //冗余ACK的数量
	bool waitingState;				//是否处于等待Ack的状态
	deque<Packet> packetWindow;     //发送方窗口的packet队列
	Packet packetWaitingAck;		//已发送但未确认的packet

public:
	bool getWaitingState();
	bool send(const Message& message);						//发送应用层下来的Message，由NetworkServiceSimulator调用,如果发送方成功地将Message发送到网络层，返回true;如果因为发送方处于等待正确确认状态而拒绝发送Message，则返回false
	void receive(const Packet& ackPkt);						//接受确认Ack，将被NetworkServiceSimulator调用	
	void timeoutHandler(int seqNum);					//Timeout handler，将被NetworkServiceSimulator调用

public:
	TCPRdtSender();
	virtual ~TCPRdtSender();
};

#endif