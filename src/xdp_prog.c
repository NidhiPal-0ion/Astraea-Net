#include <linux/bpf.h>
#include <linux/if_ether.h>
#include <linux/ip.h>
#include <linux/udp.h>
#include <linux/in.h>
#include <bpf/bpf_helpers.h>
#include <bpf/bpf_endian.h>

/* XDP AF_XDP socket map */
struct {
    __uint(type, BPF_MAP_TYPE_XSKMAP);
    __uint(max_entries, 64);
    __type(key, int);
    __type(value, int);
} xsks_map SEC(".maps");

/* Dynamic Port Configuration Map */
struct {
    __uint(type, BPF_MAP_TYPE_ARRAY);
    __uint(max_entries, 1);
    __type(key, __u32);
    __type(value, __u16); /* Target UDP Port (Network Byte Order) */
} config_map SEC(".maps");

SEC("xdp")
int xdp_bypass_prog(struct xdp_md *ctx) {
    void *data_end = (void *)(long)ctx->data_end;
    void *data = (void *)(long)ctx->data;

    struct ethhdr *eth = data;
    if ((void *)(eth + 1) > data_end)
        return XDP_PASS;

    /* Only process IPv4 Packets */
    if (eth->h_proto != bpf_htons(ETH_P_IP))
        return XDP_PASS;

    struct iphdr *ip = (struct iphdr *)(eth + 1);
    if ((void *)(ip + 1) > data_end)
        return XDP_PASS;

    /* Only process UDP Packets */
    if (ip->protocol != IPPROTO_UDP)
        return XDP_PASS;

    /* Compute offset to UDP header accounting for variable IP header lengths */
    struct udphdr *udp = (struct udphdr *)((void *)ip + (ip->ihl * 4));
    if ((void *)(udp + 1) > data_end)
        return XDP_PASS;

    /* Lookup our target port from the configuration map */
    __u32 key = 0;
    __u16 *target_port = bpf_map_lookup_elem(&config_map, &key);
    
    /* If the port doesn't match our config, let Linux networking stack handle it */
    if (!target_port || udp->dest != *target_port) {
        return XDP_PASS;
    }

    /* Target Port Matched! Bypass Kernel and Redirect to AF_XDP socket directly.
     * We map the incoming Rx queue index to the corresponding AF_XDP socket.
     */
    return bpf_redirect_map(&xsks_map, ctx->rx_queue_index, XDP_PASS);
}

char _license[] SEC("license") = "GPL";
