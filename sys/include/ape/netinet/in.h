#ifndef __netinet_in__
#define __netinet_in__

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Copyright (c) 1982, 1986, 1990 Regents of the University of California.
 * All rights reserved.
 *
 * Redistribution is only permitted until one year after the first shipment
 * of 4.4BSD by the Regents.  Otherwise, redistribution and use in source and
 * binary forms are permitted provided that: (1) source distributions retain
 * this entire copyright notice and comment, and (2) distributions including
 * binaries display the following acknowledgement:  This product includes
 * software developed by the University of California, Berkeley and its
 * contributors'' in the documentation or other materials provided with the
 * distribution and in all advertising materials mentioning features or use
 * of this software.  Neither the name of the University nor the names of
 * its contributors may be used to endorse or promote products derived from
 * this software without specific prior written permission.
 * THIS SOFTWARE IS PROVIDED AS IS'' AND WITHOUT ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, WITHOUT LIMITATION, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE.
 *
 *	@(#)in.h	7.10 (Berkeley) 6/28/90 plus MULTICAST 1.1
 */

/*
 * Constants and structures defined by the internet system,
 * Per RFC 790, September 1981.
 */

/*
 * Protocols
 */
#define	IPPROTO_IP		0		/* dummy for IP */
#define	IPPROTO_ICMP		1		/* control message protocol */
#define	IPPROTO_GGP		3		/* gateway^2 (deprecated) */
#define	IPPROTO_TCP		6		/* tcp */
#define	IPPROTO_EGP		8		/* exterior gateway protocol */
#define	IPPROTO_PUP		12		/* pup */
#define	IPPROTO_UDP		17		/* user datagram protocol */
#define	IPPROTO_IDP		22		/* xns idp */
#define	IPPROTO_TP		29 		/* tp-4 w/ class negotiation */
#define	IPPROTO_EON		80		/* ISO cnlp */

#define	IPPROTO_RAW		255		/* raw IP packet */
#define	IPPROTO_MAX		256
#define	IPPROTO_IPV6		41		/* IPv6 header */


/*
 * Local port number conventions:
 * Ports < IPPORT_RESERVED are reserved for
 * privileged processes (e.g. root).
 * Ports > IPPORT_USERRESERVED are reserved
 * for servers, not necessarily privileged.
 */
#define	IPPORT_RESERVED		1024
#define	IPPORT_USERRESERVED	5000

/*
 * Internet address (a structure for historical reasons)
 */
struct in_addr {
	unsigned long s_addr;
};

/*
 * Definitions of bits in internet address integers.
 * On subnets, the decomposition of addresses to host and net parts
 * is done according to subnet mask, not the masks here.
 */
#define	IN_CLASSA(i)		(((long)(i) & 0x80000000) == 0)
#define	IN_CLASSA_NET		0xff000000
#define	IN_CLASSA_NSHIFT	24
#define	IN_CLASSA_HOST		0x00ffffff
#define	IN_CLASSA_MAX		128

#define	IN_CLASSB(i)		(((long)(i) & 0xc0000000) == 0x80000000)
#define	IN_CLASSB_NET		0xffff0000
#define	IN_CLASSB_NSHIFT	16
#define	IN_CLASSB_HOST		0x0000ffff
#define	IN_CLASSB_MAX		65536

#define	IN_CLASSC(i)		(((long)(i) & 0xe0000000) == 0xc0000000)
#define	IN_CLASSC_NET		0xffffff00
#define	IN_CLASSC_NSHIFT	8
#define	IN_CLASSC_HOST		0x000000ff

#define	IN_CLASSD(i)		(((long)(i) & 0xf0000000) == 0xe0000000)
#define	IN_MULTICAST(i)		IN_CLASSD(i)

#define	IN_EXPERIMENTAL(i)	(((long)(i) & 0xe0000000) == 0xe0000000)
#define	IN_BADCLASS(i)		(((long)(i) & 0xf0000000) == 0xf0000000)

#define	INADDR_ANY		((unsigned long)0x00000000)
#define	INADDR_BROADCAST	((unsigned long)0xffffffff)	/* must be masked */
#define	INADDR_LOOPBACK		((unsigned long)0x7f000001)
#define INADDR_NONE		((unsigned long)0xffffffff)	/* -1 return */

#define	IN_LOOPBACKNET		127			/* official! */

/*
 * IPv6 internet address.
 */ 
struct in6_addr {
	unsigned char s6_addr[16];
};

extern struct in6_addr in6addr_any;
extern struct in6_addr in6addr_loopback;

#define IN6ADDR_ANY_INIT \
	{{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, \
	   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }}

#define IN6ADDR_LOOPBACK_INIT \
	{{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, \
	   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01 }}

/* IPv6 address test macros (POSIX / RFC 3493) */
#include <string.h>
#define IN6_ARE_ADDR_EQUAL(a,b) \
	(memcmp(&(a)->s6_addr[0], &(b)->s6_addr[0], 16) == 0)

#define IN6_IS_ADDR_UNSPECIFIED(a) \
	(((a)->s6_addr[0]  | (a)->s6_addr[1]  | (a)->s6_addr[2]  | \
	  (a)->s6_addr[3]  | (a)->s6_addr[4]  | (a)->s6_addr[5]  | \
	  (a)->s6_addr[6]  | (a)->s6_addr[7]  | (a)->s6_addr[8]  | \
	  (a)->s6_addr[9]  | (a)->s6_addr[10] | (a)->s6_addr[11] | \
	  (a)->s6_addr[12] | (a)->s6_addr[13] | (a)->s6_addr[14] | \
	  (a)->s6_addr[15]) == 0)

#define IN6_IS_ADDR_LOOPBACK(a) \
	((a)->s6_addr[0]  == 0 && (a)->s6_addr[1]  == 0 && \
	 (a)->s6_addr[2]  == 0 && (a)->s6_addr[3]  == 0 && \
	 (a)->s6_addr[4]  == 0 && (a)->s6_addr[5]  == 0 && \
	 (a)->s6_addr[6]  == 0 && (a)->s6_addr[7]  == 0 && \
	 (a)->s6_addr[8]  == 0 && (a)->s6_addr[9]  == 0 && \
	 (a)->s6_addr[10] == 0 && (a)->s6_addr[11] == 0 && \
	 (a)->s6_addr[12] == 0 && (a)->s6_addr[13] == 0 && \
	 (a)->s6_addr[14] == 0 && (a)->s6_addr[15] == 1)

/* ::ffff:0:0/96 — IPv4-mapped */
#define IN6_IS_ADDR_V4MAPPED(a) \
	((a)->s6_addr[0]  == 0 && (a)->s6_addr[1]  == 0 && \
	 (a)->s6_addr[2]  == 0 && (a)->s6_addr[3]  == 0 && \
	 (a)->s6_addr[4]  == 0 && (a)->s6_addr[5]  == 0 && \
	 (a)->s6_addr[6]  == 0 && (a)->s6_addr[7]  == 0 && \
	 (a)->s6_addr[8]  == 0 && (a)->s6_addr[9]  == 0 && \
	 (a)->s6_addr[10] == 0xff && (a)->s6_addr[11] == 0xff)

/* ::0.0.0.0/96 — IPv4-compatible (deprecated) */
#define IN6_IS_ADDR_V4COMPAT(a) \
	((a)->s6_addr[0]  == 0 && (a)->s6_addr[1]  == 0 && \
	 (a)->s6_addr[2]  == 0 && (a)->s6_addr[3]  == 0 && \
	 (a)->s6_addr[4]  == 0 && (a)->s6_addr[5]  == 0 && \
	 (a)->s6_addr[6]  == 0 && (a)->s6_addr[7]  == 0 && \
	 (a)->s6_addr[8]  == 0 && (a)->s6_addr[9]  == 0 && \
	 (a)->s6_addr[10] == 0 && (a)->s6_addr[11] == 0 && \
	 !((a)->s6_addr[12] == 0 && (a)->s6_addr[13] == 0 && \
	   (a)->s6_addr[14] == 0 && \
	   ((a)->s6_addr[15] == 0 || (a)->s6_addr[15] == 1)))

#define IN6_IS_ADDR_MULTICAST(a) ((a)->s6_addr[0] == 0xff)
#define IN6_IS_ADDR_LINKLOCAL(a) \
	((a)->s6_addr[0] == 0xfe && ((a)->s6_addr[1] & 0xc0) == 0x80)
#define IN6_IS_ADDR_SITELOCAL(a) \
	((a)->s6_addr[0] == 0xfe && ((a)->s6_addr[1] & 0xc0) == 0xc0)
#define IN6_IS_ADDR_MC_NODELOCAL(a) \
	(IN6_IS_ADDR_MULTICAST(a) && (((a)->s6_addr[1] & 0xf) == 0x1))
#define IN6_IS_ADDR_MC_LINKLOCAL(a) \
	(IN6_IS_ADDR_MULTICAST(a) && (((a)->s6_addr[1] & 0xf) == 0x2))
#define IN6_IS_ADDR_MC_SITELOCAL(a) \
	(IN6_IS_ADDR_MULTICAST(a) && (((a)->s6_addr[1] & 0xf) == 0x5))
#define IN6_IS_ADDR_MC_ORGLOCAL(a) \
	(IN6_IS_ADDR_MULTICAST(a) && (((a)->s6_addr[1] & 0xf) == 0x8))
#define IN6_IS_ADDR_MC_GLOBAL(a) \
	(IN6_IS_ADDR_MULTICAST(a) && (((a)->s6_addr[1] & 0xf) == 0xe))

/*
 * Socket address, internet style.
 */
struct sockaddr_in {
	short		sin_family;
	unsigned short	sin_port;
	struct in_addr	sin_addr;
	char		sin_zero[8];
};

struct sockaddr_in6 {
	short		sin6_family;
	unsigned short	sin6_port;
	unsigned long	sin6_flowinfo;
	struct in6_addr	sin6_addr;
	unsigned long	sin6_scope_id;
};

/*
 * Structure used to describe IP options.
 * Used to store options internally, to pass them to a process,
 * or to restore options retrieved earlier.
 * The ip_dst is used for the first-hop gateway when using a source route
 * (this gets put into the header proper).
 */
struct ip_opts {
	struct	in_addr ip_dst;		/* first hop, 0 w/o src rt */
	char	ip_opts[40];		/* actually variable in size */
};

/*
 * Options for use with [gs]etsockopt at the IP level.
 * First word of comment is data type; bool is stored in int.
 */
#define	IP_OPTIONS	1	/* buf/ip_opts; set/get IP per-packet options */
#define	IP_HDRINCL	7	/* int; header is included with data (raw) */
#define	IP_TOS		8	/* int; IP type of service and precedence */
#define	IP_TTL		9	/* int; IP time to live */

/*
 * IPv4 multicast. These were MISSING while the IPv6 spellings below
 * were all present -- `setsockopt' already accepts
 * IPV6_MULTICAST_HOPS, _IF and _LOOP and had no IPv4 counterpart at
 * all, so a program could name the v6 option and not the v4 one.
 * bacon's `__b2c__net_open' is what found it: it opens a MULTICAST
 * socket with IP_MULTICAST_LOOP and IP_MULTICAST_TTL and the build
 * stopped at `name not declared'.
 *
 * THE NUMBERS ARE THIS FILE'S OWN, and that is worth stating rather
 * than leaving to be assumed. 1/7/8/9 above match neither 4.4BSD
 * (1/2/3/4) nor Linux (4/3/1/2), so there is no external numbering to
 * be consistent with -- and none is needed: nothing transmits these,
 * Plan 9's kernel never sees them, and `network/socket.c' is the only
 * consumer in the tree. The one requirement is that they not collide
 * with the four above, so they continue from 10.
 *
 * `struct ip_mreq' comes with them deliberately. Defining
 * IP_ADD_MEMBERSHIP without the type of its argument would be the
 * gap this header just had for tcflush in <termios.h>: an option a
 * program can name and cannot call.
 */
#define	IP_MULTICAST_IF		10	/* struct in_addr; outgoing interface */
#define	IP_MULTICAST_TTL	11	/* u_char; hop limit for multicast */
#define	IP_MULTICAST_LOOP	12	/* u_char; loop back to this host */
#define	IP_ADD_MEMBERSHIP	13	/* struct ip_mreq; join a group */
#define	IP_DROP_MEMBERSHIP	14	/* struct ip_mreq; leave a group */

struct ip_mreq {
	struct	in_addr imr_multiaddr;	/* IP address of the group */
	struct	in_addr imr_interface;	/* local interface, or INADDR_ANY */
};

/* Options for use with [gs]etsockopt at the IPPROTO_IPV6 level. */
#define	IPV6_V6ONLY		26	/* int; only bind IPv6 addrs (RFC 3493) */
#define	IPV6_MULTICAST_HOPS	18
#define	IPV6_MULTICAST_IF	17
#define	IPV6_MULTICAST_LOOP	19
#define	IPV6_JOIN_GROUP		20
#define	IPV6_LEAVE_GROUP	21

struct ipv6_mreq {			/* the argument of those two */
	struct in6_addr	ipv6mr_multiaddr;
	unsigned int	ipv6mr_interface;
};

#define	IPV6_UNICAST_HOPS	4
#define	IPV6_RECVPKTINFO	49
#define	IPV6_PKTINFO		50

extern unsigned long	ntohl(unsigned long x);
extern unsigned short	ntohs(unsigned short x);
extern unsigned long	htonl(unsigned long x);
extern unsigned short	htons(unsigned short x);
extern unsigned long	inet_addr(char*);
extern int		inet_aton(char*, struct in_addr*);
extern char*		inet_ntoa(struct in_addr);

extern const char*	inet_ntop(int af, const void *src, char *dst, int size);
extern int		inet_pton(int af, const char *src, void *dst);

#define INET_ADDRSTRLEN		16
#define INET6_ADDRSTRLEN	46

#ifdef __cplusplus
}
#endif

#endif /* __netinet_in__ */
