//ne2k.c
//ne2000 network driver

#include "os.h"
#include "diag.h"
#include "io.h"
#include "string.h"
#include "malloc.h"
#include "../include/net/device.h"
#include "../include/net/ne2k.h"
#include "locks.h"

#define NE_BASE	 (dev->base_addr)
#define NE_CMD	 	0x00
#define NE_DATAPORT	0x10	/* NatSemi-defined port window offset. */
#define NE_RESET	0x1f	/* Issue a read to reset, a write to clear. */
#define NE_IO_EXTENT	0x20

#define NE1SM_START_PG	0x20	/* First page of TX buffer */
#define NE1SM_STOP_PG 	0x40	/* Last page +1 of RX ring */
#define NESM_START_PG	0x40	/* First page of TX buffer */
#define NESM_STOP_PG	0x80	/* Last page +1 of RX ring */

#define ENODEV 0
#define HZ 1000
#define ETHER_ADDR_LEN 16

//ne2k search ports
int netcard_portlist[] = { 0x300, 0x280, 0x320, 0x340, 0x360, 0};

//prototypes
void ne2k_detect(struct netdevice *dev);
static int ne_probe1(struct netdevice *dev, int ioaddr);

//inportb with pause
static inline char inb_p(short addr)
{
	char ret = inportb(addr);
//	outportb(0x80, 0);
	return ret;
}

//outportb with pause
static inline void outb_p(char data, short addr)
{
	outportb(addr, data);
//	outportb(0x80, 0);
}


static int ne_probe1(struct netdevice *dev, int ioaddr)
{
    int i;
    unsigned char SA_prom[32];
    int wordlength = 2;
    const char *name = NULL;
    int start_page, stop_page;
    int neX000, ctron;
    int reg0 = inb_p(ioaddr);

    if (reg0 == 0xFF)
	return ENODEV;

    /* Do a preliminary verification that we have a 8390. */
    {	int regd;
	outb_p(E8390_NODMA+E8390_PAGE1+E8390_STOP, ioaddr + E8390_CMD);
	regd = inb_p(ioaddr + 0x0d);
	outb_p(0xff, ioaddr + 0x0d);
	outb_p(E8390_NODMA+E8390_PAGE0, ioaddr + E8390_CMD);
	inb_p(ioaddr + EN0_COUNTER0); /* Clear the counter by reading. */
	if (inb_p(ioaddr + EN0_COUNTER0) != 0) {
	    outb_p(reg0, ioaddr);
	    outb_p(regd, ioaddr + 0x0d);	/* Restore the old values. */
	    return ENODEV;
	}
    }

    print("NE2K: ethercard probe at 0x%x:", ioaddr);

    /* Reset card. Who knows what dain-bramaged state it was left in. */

    	//unsigned long reset_start_time = jiffies;

	/* DON'T change these to inb_p/outb_p or reset will fail on clones. */
	outportb(ioaddr + NE_RESET, inportb(ioaddr + NE_RESET));

	while ((inportb(ioaddr + EN0_ISR) & ENISR_RESET) == 0)
	{
			__asm__ volatile("nop\n\t"
				"nop\n\t"
				"nop\n\t"
				"nop\n\t"
				"nop\n\t"
				"nop\n\t");
	}

	outb_p(0xff, ioaddr + EN0_ISR);		/* Ack all intr. */


    /* Read the 16 bytes of station address PROM.
       We must first initialize registers, similar to NS8390_init(eifdev, 0).
       We can't reliably read the SAPROM address without this.
       (I learned the hard way!). */

	struct {unsigned char value, offset; } program_seq[] = {
	    {E8390_NODMA+E8390_PAGE0+E8390_STOP, E8390_CMD}, /* Select page 0*/
	    {0x48,	EN0_DCFG},	/* Set byte-wide (0x48) access. */
	    {0x00,	EN0_RCNTLO},	/* Clear the count regs. */
	    {0x00,	EN0_RCNTHI},
	    {0x00,	EN0_IMR},	/* Mask completion irq. */
	    {0xFF,	EN0_ISR},
	    {E8390_RXOFF, EN0_RXCR},	/* 0x20  Set to monitor */
	    {E8390_TXOFF, EN0_TXCR},	/* 0x02  and loopback mode. */
	    {32,	EN0_RCNTLO},
	    {0x00,	EN0_RCNTHI},
	    {0x00,	EN0_RSARLO},	/* DMA starting at 0x0000. */
	    {0x00,	EN0_RSARHI},
	    {E8390_RREAD+E8390_START, E8390_CMD},
	};
	for (i = 0; i < (int)(sizeof(program_seq)/sizeof(program_seq[0])); i++)
	    outb_p(program_seq[i].value, ioaddr + program_seq[i].offset);

    for(i = 0; i < 32 /*sizeof(SA_prom)*/; i+=2) {
	SA_prom[i] = inportb(ioaddr + NE_DATAPORT);
	SA_prom[i+1] = inportb(ioaddr + NE_DATAPORT);
	if (SA_prom[i] != SA_prom[i+1])
	    wordlength = 1;
    }

    if (wordlength == 2) {
	/* We must set the 8390 for word mode. */
	outb_p(0x49, ioaddr + EN0_DCFG);
	/* We used to reset the ethercard here, but it doesn't seem
	   to be necessary. */
	/* Un-double the SA_prom values. */
	for (i = 0; i < 16; i++)
	    SA_prom[i] = SA_prom[i+i];
	start_page = NESM_START_PG;
	stop_page = NESM_STOP_PG;
    } else {
	start_page = NE1SM_START_PG;
	stop_page = NE1SM_STOP_PG;
    }

    for(i = 0; i < ETHER_ADDR_LEN; i++) {
	dev->dev_addr[i] = SA_prom[i];
	print(" %x", SA_prom[i]);
    }
	print("\n");

    neX000 = (SA_prom[14] == 0x57  &&  SA_prom[15] == 0x57);
    ctron =  (SA_prom[0] == 0x00 && SA_prom[1] == 0x00 && SA_prom[2] == 0x1d);

    /* Set up the rest of the parameters. */
    if (neX000) {
	name = (wordlength == 2) ? "NE2000" : "NE1000";
    } else if (ctron) {
	name = "Cabletron";
	start_page = 0x01;
	stop_page = (wordlength == 2) ? 0x40 : 0x20;
    } else {


    }

    // Not used yet
    (void)name;
    (void)start_page;
    (void)stop_page;

    return 0;
}

void entry(void)
{
	struct netdevice *ne2k = malloc(sizeof(struct netdevice));
	
	//housekeeping
	set_ipc_name("NET-ne2k");
     
	//try to detect ne2k
	ne2k_detect(ne2k);
     
	while(1) i_give_up();
}

void ne2k_detect(struct netdevice *dev)
{
	int *port;
	
	//grab_ioports(0, 1);
//	grab_ioports(0x80, 1);
	
	// probe for card at address 
	for (port = &netcard_portlist[0]; *port; port++)
	{
		grab_ioports(*port, 0x1f);

		if(inportb(*port) != 0xff)
		{
			//grab_startup_lock();
			print("NE2K: Found Network adapter\n");
			
			// now install adapter
			print("%d\n", ne_probe1(dev, *port));
			//release_startup_lock();
			return;
		}else{
			release_ioports(*port, 0x10);
		}
	}

	print("NE2K: No network adapters found\n");
}


