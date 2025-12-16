// TCP可靠传输协议主程序入口
// 本程序实现基于TCP协议的可靠运输层，仅支持单向数据传输
// 可指定报文序号的二进制位数和窗口大小
// 作者：苏锦超/U202315761
// 日期：2025/10/9

#include "stdafx.h"
#include "Global.h"
#include "RdtSender.h"
#include "RdtReceiver.h"
#include "TCPRdtSender.h"
#include "TCPRdtReceiver.h"
#include <cstdio>

int main(int argc, char* argv[])
{
	FILE* fp = nullptr;
	if (freopen_s(&fp, "sr_log.txt", "w", stdout) != 0) { fprintf(stderr, "redirect failed\n"); return 1; }
	RdtSender* ps = new TCPRdtSender();
	RdtReceiver* pr = new TCPRdtReceiver();
	pns->setRunMode(0);  //VERBOS模式
	//pns->setRunMode(1);  //安静模式
	pns->init();
	pns->setRtdSender(ps);
	pns->setRtdReceiver(pr);
	pns->setInputFile("D:\\VS2022\\source\\repos\\RDT\\Windows VS2017\\input.txt");
	pns->setOutputFile("D:\\VS2022\\source\\repos\\RDT\\Windows VS2017\\output.txt");

	pns->start();

	delete ps;
	delete pr;
	delete pUtils;									//指向唯一的工具类实例，只在main函数结束前delete
	delete pns;										//指向唯一的模拟网络环境类实例，只在main函数结束前delete

	return 0;
}