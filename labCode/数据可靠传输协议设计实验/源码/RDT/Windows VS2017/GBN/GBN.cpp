// GBN可靠传输协议主程序入口
// 本程序实现基于GBN（Go-Back-N）协议的可靠运输层，仅支持单向数据传输
// 可指定报文序号的二进制位数和窗口大小
// 作者：苏锦超
// 日期：2025.10.11

#include "stdafx.h"
#include "Global.h"
#include "RdtSender.h"
#include "RdtReceiver.h"
#include "GBNRdtSender.h"
#include "GBNRdtReceiver.h"
#include "cstdio"

int main(int argc, char* argv[])
{
    FILE* fp = nullptr;
    if (freopen_s(&fp, "gbn_log.txt", "w", stdout) != 0) { fprintf(stderr, "redirect failed\n"); return 1; }
    // 指定序号位数和窗口大小，例如3位序号，窗口大小为4
    // 可根据实验要求修改参数
    RdtSender* ps = new GBNRdtSender(3, 4); // 发送方，3位序号，窗口4
    RdtReceiver* pr = new GBNRdtReceiver(3); // 接收方，3位序号
    // pns->setRunMode(0);  //VERBOS模式，详细输出
    pns->setRunMode(0);  //安静模式，简要输出
    pns->init();
    pns->setRtdSender(ps);
    pns->setRtdReceiver(pr);
    // 设置输入输出文件路径
    pns->setInputFile("D:\\VS2022\\source\\repos\\RDT\\Windows VS2017\\input.txt");
    pns->setOutputFile("D:\\VS2022\\source\\repos\\RDT\\Windows VS2017\\output.txt");

    // 启动仿真
    pns->start();

    // 释放资源
    delete ps;
    delete pr;
    delete pUtils; // 只在main函数结束前delete
    delete pns;    // 只在main函数结束前delete

    return 0;
}

