#!/usr/bin/env python3
from mininet.topo import Topo
from mininet.net import Mininet
from mininet.node import OVSSwitch
from mininet.cli import CLI
from mininet.log import setLogLevel, info
from mininet.clean import cleanup
from time import sleep


class FatTreeTopo(Topo):
    def __init__(self, k=4):
        super(FatTreeTopo, self).__init__()
        self.k = k
        self.pod_num = k
        self.edge_per_pod = k // 2
        self.agg_per_pod = k // 2
        self.core_total = (k // 2) ** 2

        self._create_switches()
        self._create_hosts()
        self._create_links()

    def _create_switches(self):
        self.edge_switches = []
        self.agg_switches = []
        self.core_switches = []

        for pod in range(self.pod_num):
            pod_edges = []
            for e in range(self.edge_per_pod):
                pod_edges.append(self.addSwitch(f'e{pod}{e}'))
            self.edge_switches.append(pod_edges)

        for pod in range(self.pod_num):
            pod_aggs = []
            for a in range(self.agg_per_pod):
                pod_aggs.append(self.addSwitch(f'a{pod}{a}'))
            self.agg_switches.append(pod_aggs)

        for c in range(self.core_total):
            self.core_switches.append(self.addSwitch(f'c{c}'))

    def _create_hosts(self):
        self.host_list = []
        host_id = 1
        for pod in range(self.pod_num):
            pod_hosts = []
            for e in range(self.edge_per_pod):
                edge_hosts = []
                for h in range(self.edge_per_pod):
                    ip = f'10.{pod + 1}.{e + 1}.{h + 1}'
                    name = f'h{host_id}'
                    edge_hosts.append(self.addHost(name, ip=ip))
                    host_id += 1
                pod_hosts.append(edge_hosts)
            self.host_list.append(pod_hosts)

    def _create_links(self):
        for pod in range(self.pod_num):
            for e in range(self.edge_per_pod):
                for h in range(self.edge_per_pod):
                    self.addLink(self.host_list[pod][e][h], self.edge_switches[pod][e])

        for pod in range(self.pod_num):
            for e in range(self.edge_per_pod):
                for a in range(self.agg_per_pod):
                    self.addLink(self.edge_switches[pod][e], self.agg_switches[pod][a])

        for pod in range(self.pod_num):
            for a in range(self.agg_per_pod):
                for i in range(self.edge_per_pod):
                    core_idx = a * (self.edge_per_pod) + i
                    self.addLink(self.agg_switches[pod][a], self.core_switches[core_idx])


def run_fat_tree():
    setLogLevel('info')

    info("*** Cleaning up previous Mininet state ***\n")
    cleanup()

    info("*** Creating k=4 FatTree topology (NO controller) ***\n")
    topo = FatTreeTopo(k=4)
    net = Mininet(
        topo=topo,
        switch=OVSSwitch,
        controller=None,
        autoSetMacs=True
    )

    net.start()

    info("*** Enabling standalone mode and STP on all switches ***\n")
    for sw in net.switches:
        sw.cmd('ovs-vsctl set-fail-mode', sw.name, 'standalone')
        sw.cmd('ovs-vsctl set Bridge', sw.name, 'stp_enable=true')
        info(f"  {sw.name} → standalone + STP enabled\n")

    info("*** Waiting for STP to converge (30 seconds) ***\n")
    sleep(30)

    info("\n Network is ready! Please run the following commands in Mininet CLI:\n")
    info("    pingall     \n")
    info("    net         \n")
    info("    nodes       \n")
    info("    sh ovs-appctl fdb/show e00   \n\n")

    CLI(net)
    net.stop()
    info("*** FatTree experiment completed. ***\n")


if __name__ == '__main__':
    run_fat_tree()
