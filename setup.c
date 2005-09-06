//ne2k.c
//ne2000 network driver

#include "os.h"
#include "diag.h"
#include "io.h"
#include "string.h"
#include "malloc.h"
#include "main.h"
#include "types.h"
#include "time.h"
#include "shared.h"

#define NE1SM_START_PG	0x20	/* First page of TX buffer */
#define NE1SM_STOP_PG 	0x40	/* Last page +1 of RX ring */
#define NESM_START_PG	0x40	/* First page of TX buffer */
#define NESM_STOP_PG	0x80	/* Last page +1 of RX ring */

#define HZ 1000
#define ETHER_ADDR_LEN 16

#define TX_PAGES 12  /* Two Tx slots */


bool ne_probe(struct net_dev *dev){
	int *port, ports[] = { 0x300, 0x280, 0x320, 0x340, 0x360, 0};
	int ioaddr = dev->ioaddr;
	if(ioaddr < 0)
		return false;
	if(ioaddr > 0x100){
		grab_ioports(ioaddr, 0x1f);
		if(!ne1probe(ioaddr, dev)){
			release_ioports(ioaddr,0x1f);
			return false;
		}else{
			return true;
		}
	}
	for (port = &ports[0]; *port; port++){
		dev->irq = 0; // just to be sure
		grab_ioports(*port, 0x1f);
		if(inportb(*port) != 0xff && ne1probe(*port, dev)){
			dev->ioaddr = *port;
			return true;
		}
		release_ioports(*port,0x1f);
	}
	return false;
}

bool ne1probe(int ioaddr, struct net_dev *dev){
	int i;
	unsigned char SA_prom[32];
	int wordlength = 2;
	int start_page, stop_page;
	int neX000, ctron, dlink, dfi;
	int reg0 = inportb(ioaddr);

	if(reg0 == 0xFF){
		return false;
	}

	{   
		int regd;
		outportb(ioaddr + E8390_CMD, E8390_NODMA + E8390_PAGE1 + E8390_STOP);
		regd = inb_p(ioaddr + 0x0d);
		outb_p(ioaddr + 0x0d,0xf6);
		outb_p(ioaddr + E8390_CMD, E8390_NODMA + E8390_PAGE0);
		inb_p(ioaddr + EN0_COUNTER0); /* Clear the counter by reading. */
		if (inb_p(ioaddr + EN0_COUNTER0) != 0) {
			outb_p(ioaddr, reg0);
			outb_p(ioaddr + 0x0d, regd);  /* Restore the old values. */
			return false;
		}
	}

	dprintf("Probe at 0x%x is probably NE2k\n",ioaddr);
	
	// Read the SAPROM now , decide if its 8 bit or 16 bit interface
	{
		struct {unsigned char value, offset; } program_seq[] = {
			{E8390_NODMA + E8390_PAGE0 + E8390_STOP, E8390_CMD}, /* Select page 0*/
			{0x48,      EN0_DCFG},      /* Set byte-wide (0x48) access. */
			{0x00,      EN0_RCNTLO},    /* Clear the count regs. */
			{0x00,      EN0_RCNTHI},
			{0x00,      EN0_IMR},       /* Mask completion irq. */
			{0xFF,      EN0_ISR},
			{E8390_RXOFF, EN0_RXCR},    /* 0x20  Set to monitor */
			{E8390_TXOFF, EN0_TXCR},    /* 0x02  and loopback mode. */
			{32,        EN0_RCNTLO},
			{0x00,      EN0_RCNTHI},
			{0x00,      EN0_RSARLO},    /* DMA starting at 0x0000. */
			{0x00,      EN0_RSARHI},
			{E8390_RREAD + E8390_START, E8390_CMD},
		};
		for (i = 0; i < (int)(sizeof(program_seq)/sizeof(program_seq[0])); i++)
			outb_p(ioaddr + program_seq[i].offset, program_seq[i].value);
	}

	for(i = 0; i < 32; i+=2) {
		SA_prom[i] = inportb(ioaddr + NE_DATAPORT);
		SA_prom[i+1] = inportb(ioaddr + NE_DATAPORT);
		if (SA_prom[i] != SA_prom[i+1])
			wordlength = 1;
	}

	if (wordlength == 2) {
	/* We must set the 8390 for word mode. */
		outb_p(ioaddr + EN0_DCFG, 0x49);
	/* We used to reset the ethercard here, but it doesn't seem
	   to be necessary. */
	/* Un-double the SA_prom values. */
		for (i = 0; i < 16; i++)
			SA_prom[i] = SA_prom[i+i];
	}

	for(i=0;i<6;i++){
		dev->net.mac[i] = SA_prom[i];
	}


	neX000 = (SA_prom[14] == 0x57  &&  SA_prom[15] == 0x57);
	ctron =  (SA_prom[0] == 0x00 && SA_prom[1] == 0x00 && SA_prom[2] == 0x1d);
	dlink =  (SA_prom[0] == 0x00 && SA_prom[1] == 0xDE && SA_prom[2] == 0x01);
	dfi   =  (SA_prom[0] == 'D' && SA_prom[1] == 'F' && SA_prom[2] == 'I');

	/* Set up the rest of the parameters. */
	if (neX000 || dlink || dfi) {
		if (wordlength == 2) {
			start_page = NESM_START_PG;
			stop_page = NESM_STOP_PG;
		} else {
			start_page = NE1SM_START_PG;
			stop_page = NE1SM_STOP_PG;
		}
	} else if (ctron) {
		start_page = 0x01;
		stop_page = (wordlength == 2) ? 0x40 : 0x20;
	} else {
		return false; // not NE2k
	}

	if(dev->irq < 2){ // automatic irq detection
		outb_p(ioaddr + EN0_IMR, 0x50); // enable one interrupt
		outb_p(ioaddr + EN0_RCNTLO, 0x00);
		outb_p(ioaddr + EN0_RCNTHI, 0x00);
		outb_p(ioaddr, E8390_RREAD + E8390_START); // trigger the interrupt
		outb_p(ioaddr + EN0_IMR, 0x00); // mask it
		dev->irq = shared_page->last_irq;
	}else if(dev->irq == 2){
		dev->irq = 9;
	}

	dev->ioaddr = ioaddr; // i think were done lets set the ioaddr in the dev struct

	dprintf("NE2k found at 0x%x, mac %x:%x:%x:%x:%x:%x irq assumed %i\n",dev->ioaddr,dev->net.mac[0],dev->net.mac[1],dev->net.mac[2],dev->net.mac[3],dev->net.mac[4],dev->net.mac[5],dev->irq); // tell us all about the ne2k adaptor

	ethdev_init(dev);

	ei_status.tx_start_page = start_page;
	ei_status.stop_page = stop_page;
	ei_status.word16 = (wordlength == 2);
	ei_status.rx_start_page = start_page + TX_PAGES;

	NS8390_init(dev,1); // and start her up
	return true;
}

int ethdev_init(struct net_dev *dev){
	if(dev->priv == NULL){
		dev->priv = malloc(sizeof(struct ei_device));
		memset(dev->priv,0,sizeof(struct ei_device));
	}

	//dev->net.type = AF_INET;

	return 0;
}

void NS8390_init(struct net_dev *dev, int startp){
	int e8390_base = dev->ioaddr;
	
	int i;
	int endcfg = ei_status.word16 ? (0x48 | ENDCFG_WTS ) : 0x48;

	// follow Nat Semi's reco's for initing the DP83902 
	outb_p(e8390_base, E8390_NODMA + E8390_PAGE0 + E8390_STOP);
	outb_p(e8390_base + EN0_DCFG , endcfg);
	//  clear remote byte count register
	outb_p(e8390_base + EN0_RCNTLO , 0x00);
	outb_p(e8390_base + EN0_RCNTHI , 0x00);
	// set to monitor and loopback mode -- vital
	outb_p(e8390_base + EN0_RXCR , E8390_RXOFF);
	outb_p(e8390_base + EN0_TXCR , E8390_TXOFF);
	// set transmit page and recv ring
	outb_p(e8390_base + EN0_TPSR , ei_status.tx_start_page);
	ei_status.tx1 = ei_status.tx2 = 0;
	outb_p(e8390_base + EN0_STARTPG , ei_status.rx_start_page);
	outb_p(e8390_base + EN0_BOUNDARY , ei_status.stop_page-1);
	ei_status.current_page = ei_status.rx_start_page;
	outb_p(e8390_base + EN0_STOPPG, ei_status.stop_page);
	// clear the pending interrupt and mask
	outb_p(e8390_base + EN0_ISR, 0xFF);
	outb_p(e8390_base + EN0_IMR, 0x00);

	// copy the station  address into the DS8390 regs
	// set multicast hash to recv all multicast
	outb_p(e8390_base , E8390_NODMA + E8390_PAGE1 + E8390_STOP);
	for(i=0;i<6;i++){
		outb_p(e8390_base + EN1_PHYS + i , dev->net.mac[i]);
	}
	
	// init the multicast list to accept-all
	// if we enable multicast higher levels (NET and such) can filter
	for(i=0;i<8;i++){
		outb_p(e8390_base + EN1_MULT + i , 0xff);
	}
	outb_p(e8390_base + EN1_CURPAG , ei_status.rx_start_page);
	outb_p(e8390_base , E8390_NODMA + E8390_PAGE0 + E8390_STOP);
	
	ei_status.tx1 = ei_status.tx2 = 0;
	ei_status.txing = 0;

	if(startp) {
		outb_p(e8390_base + EN0_ISR , 0xff);
		outb_p(e8390_base + EN0_IMR , ENISR_ALL);
		outb_p(e8390_base , E8390_NODMA + E8390_PAGE0 + E8390_START);
		outb_p(e8390_base + EN0_TXCR , E8390_TXCONFIG); // xmit on
		outb_p(e8390_base + EN0_RXCR , E8390_RXCONFIG); // rx on
	}
	return;
}
