typedef struct Rock Rock;

enum
{
	Ctlsize=	128,

	/* states */
	Sopen=	0,
	Sbound,
	Sconnected,

	/* types of name */
	Tsys=	0,
	Tip,
	Tdom,
};

/*
 *  since BSD programs expect to perform both control and data functions
 *  through a single fd, we need to hide enough info under a rock to
 *  be able to open the control file when we need it.
 */
struct Rock
{
	Rock		*next;
	/*
	 * dev_t/ino_t, not `unsigned long' -- which is 32 bits here, so
	 * these truncated a 64-bit qid independently of whatever
	 * <sys/types.h> said, and would have gone on doing it after
	 * that header was widened.  *Widening a typedef only reaches
	 * the copies that were declared with it.*
	 */
	dev_t		dev;		/* inode & dev of data file */
	ino_t		inode;		/* ... */
	int		domain;		/* from socket call */
	int		stype;		/* ... */
	int		protocol;	/* ... */
	struct sockaddr	addr;		/* address from bind */
	int		reserved;	/* use a priveledged port # (< 1024) */
	int		announced;	/* bind had to issue announce before listen */
	struct sockaddr	raddr;		/* peer address */
	char		ctl[Ctlsize];	/* name of control file (if any) */
	int		other;		/* fd of the remote end for Unix domain */
	/*
	 * APPENDED, never inserted: this struct is shared by every object
	 * in ap/network, and inserting a field would change the offset of
	 * every one after it for any object that did not get rebuilt.
	 *
	 * A connect() in progress on a NON-BLOCKING socket. Plan 9's
	 * connect is a write to the ctl file and that write blocks until
	 * the conversation is made or refused, so "in progress" has to be
	 * another process doing it. See network/connect.c.
	 */
	int		cpid;		/* the process doing the connect, 0 none */
	int		cfd;		/* the pipe it reports its errno on */
	int		cerr;		/* that errno once read, -1 until then */
};

extern Rock*	_sock_findrock(int, struct stat*);
extern Rock*	_sock_newrock(int);
extern void	_sock_srvname(char*, char*);
extern int	_sock_srv(char*, int);
extern int	_sock_data(int, char*, int, int, int, Rock**);
extern int	_sock_ipattr(char*);
extern void*	_sock_inip(struct sockaddr*);
extern int	_sock_inport(struct sockaddr*);
extern int	_sock_inisany(int af, void *addr);
extern int	_sock_inaddr(int, char*, char*, void*, int*);
extern void	_sock_ingetaddr(Rock*, void*, int*, char*);
extern char*	_sock_ntop(int af, void *addr, char *d, int n);
extern char*	_sock_inaddr2string(Rock *r, char *dest, int dlen);
extern int	_sock_connectdone(Rock*);
extern void	_sock_settled(Rock*);
