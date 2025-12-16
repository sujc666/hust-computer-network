from os_ken.base import app_manager
from os_ken.controller import ofp_event
from os_ken.controller.handler import MAIN_DISPATCHER, CONFIG_DISPATCHER
from os_ken.controller.handler import set_ev_cls
from os_ken.ofproto import ofproto_v1_3
from os_ken.lib.packet import packet
from os_ken.lib.packet import ethernet
from os_ken.lib.packet import arp
from os_ken.lib.packet import ether_types

ETHERNET = ethernet.ethernet.__name__
ETHERNET_MULTICAST = "ff:ff:ff:ff:ff:ff"
ARP = arp.arp.__name__


class Switch_Dict(app_manager.OSKenApp):
    OFP_VERSIONS = [ofproto_v1_3.OFP_VERSION]

    def __init__(self, *args, **kwargs):
        super(Switch_Dict, self).__init__(*args, **kwargs)
        self.flag = 0  # only modify once
        self.mac_to_port = {}  # global data structure for MAC learning
        self.disabled_ports = set()  # track disabled ports

    def add_flow(self, datapath, priority, match, actions, idle_timeout=0, hard_timeout=0):
        dp = datapath
        ofp = dp.ofproto
        parser = dp.ofproto_parser
        inst = [parser.OFPInstructionActions(ofp.OFPIT_APPLY_ACTIONS, actions)]
        mod = parser.OFPFlowMod(datapath=dp, priority=priority,
                                idle_timeout=idle_timeout,
                                hard_timeout=hard_timeout,
                                match=match, instructions=inst)
        dp.send_msg(mod)

    @set_ev_cls(ofp_event.EventOFPSwitchFeatures, CONFIG_DISPATCHER)
    def switch_features_handler(self, ev):
        msg = ev.msg
        dp = msg.datapath
        ofp = dp.ofproto
        parser = dp.ofproto_parser
        match = parser.OFPMatch()
        actions = [parser.OFPActionOutput(ofp.OFPP_CONTROLLER, ofp.OFPCML_NO_BUFFER)]
        self.add_flow(dp, 0, match, actions)

    def disable_port(self, datapath, port_no):
        """Disable a switch port to break loop"""
        ofp = datapath.ofproto
        parser = datapath.ofproto_parser
        
        port_mod = parser.OFPPortMod(
            datapath=datapath,
            port_no=port_no,
            hw_addr='00:00:00:00:00:00',
            config=ofp.OFPPC_PORT_DOWN,
            mask=ofp.OFPPC_PORT_DOWN,
            advertise=0
        )
        datapath.send_msg(port_mod)
        self.disabled_ports.add(port_no)
        self.logger.info("已确定端口映射: s1端口3->s3, s1端口4->s4")
        self.logger.info("已禁用交换机s1的端口%d来打破环路", port_no)

    @set_ev_cls(ofp_event.EventOFPPacketIn, MAIN_DISPATCHER)
    def packet_in_handler(self, ev):
        msg = ev.msg
        dp = msg.datapath
        ofp = dp.ofproto
        parser = dp.ofproto_parser

        dpid = dp.id
        in_port = msg.match['in_port']
        
        # 环路消除逻辑 - 在s1上禁用冗余连接
        # 基于分析结果：端口3连接s3，端口4连接s4
        if dpid == 1 and self.flag == 0:
            # 选择禁用端口4 (s1-s4连接)
            # 也可以选择 target_port = 3 来禁用s1-s3连接
            target_port = 4
            self.disable_port(dp, target_port)
            self.flag = 1

        # 如果数据包来自禁用端口，直接忽略
        if in_port in self.disabled_ports:
            return

        pkt = packet.Packet(msg.data)
        eth_pkt = pkt.get_protocol(ethernet.ethernet)
        if not eth_pkt:
            return
            
        if eth_pkt.ethertype == ether_types.ETH_TYPE_LLDP:
            return
        if eth_pkt.ethertype == ether_types.ETH_TYPE_IPV6:
            return
            
        dst = eth_pkt.dst
        src = eth_pkt.src
        
        self.mac_to_port.setdefault(dpid, {})
        self.mac_to_port[dpid][src] = in_port
        
        if dst in self.mac_to_port[dpid]:
            out_port = self.mac_to_port[dpid][dst]
            
            # 如果目标端口被禁用，改为泛洪到其他可用端口
            if out_port in self.disabled_ports:
                flood_ports = [port for port in [1,2,3,4] 
                              if port != in_port and port not in self.disabled_ports]
                actions = [parser.OFPActionOutput(port) for port in flood_ports]
            else:
                self.logger.info("(dpid=%s, src_mac=%s, in_port=%s, dst_mac=%s, out_port=%s)", 
                               dpid, src, in_port, dst, out_port)
                
                match = parser.OFPMatch(eth_dst=dst)
                actions = [parser.OFPActionOutput(out_port)]
                self.add_flow(dp, 1, match, actions, hard_timeout=5)
            
            out = parser.OFPPacketOut(
                datapath=dp,
                buffer_id=msg.buffer_id,
                in_port=in_port,
                actions=actions,
                data=msg.data
            )
            dp.send_msg(out)
            
        else:
            # 泛洪时排除禁用端口和入端口
            flood_ports = [port for port in [1,2,3,4] 
                          if port != in_port and port not in self.disabled_ports]
            actions = [parser.OFPActionOutput(port) for port in flood_ports]
            
            out = parser.OFPPacketOut(
                datapath=dp,
                buffer_id=msg.buffer_id,
                in_port=in_port,
                actions=actions,
                data=msg.data
            )
            dp.send_msg(out)
