//ne2k.c
//ne2000 network driver

#include "os.h"
#include "diag.h"
#include "io.h"

#include "../include/net/device.h"

#define NE_CMD          0x00
#define NE_DATAPORT     0x10    /* NatSemi-defined port window offset. */
#define NE_RESET        0x20    /* Issue a read to reset, a write to clear. */
#define NE_IO_EXTENT    0x30

#define NE1SM_START_PG  0x20    /* First page of TX buffer */
#define NE1SM_STOP_PG   0x40    /* Last page +1 of RX ring */
#define NESM_START_PG   0x40    /* First page of TX buffer */
#define NESM_STOP_PG    0x80    /* Last page +1 of RX ring */

#define E8390_STOP   0x01
#define E8390_START  0x02
#define E8390_RREAD  0x08
#define E8390_NODMA  0x20
#define E8390_RWRITE 0x10

#define E8390_PAGE0  0x00
#define E8390_PAGE1  0x40

#define E8390_CMD    0x00

#define EN0_STARTPG  0x01
#define EN0_STOPPG   0x02
#define EN0_BOUNDARY 0x03
#define EN0_TPSR     0x04
#define EN0_ISR      0x07
#define EN0_RSARLO   0x08
#define EN0_RSARHI   0x09
#define EN0_RCNTLO   0x0a
#define EN0_RCNTHI   0x0b
#define EN0_RXCR     0x0c
#define EN0_TXCR     0x0d
#define EN0_COUNTER0 0x0d
#define EN0_DCFG     0x0e
#define EN0_IMR      0x0f

#define EN1_PHYS     0x01
#define EN1_CURPAG   0x07
#define EN1_MULT     0x08

#define ENDCFG_WTS   0x01

#define ENISR_ALL    0x3f

#define E8390_RXOFF 0x20		/* EN0_RXCR: Accept no packets */
#define E8390_TXOFF 0x02		/* EN0_TXCR: Transmitter off */
#define NS_RESET    0x1f	

//ne2k search ports
int ne_ports[6] = { 0x300, 0x280, 0x320, 0x340, 0x360, 0};

//prototypes
void ne2k_detect(void);
void ne2k_setup(int ioaddr);
int ne2k_probe(int ioaddr);

void entry(void)
{
     //housekeeping
     set_ipc_name("NET-ne2k");
     
     //try to detect ne2k
     ne2k_detect();
     
     while(1) i_give_up();
}

void ne2k_detect(void)
{
     int *port;
          
     /* probe for card at address */
     for (port = &ne_ports[0]; *port; port++){
     	if(inportb(*port) != 0xff){
     		print("NE2K: Found Network adapter\nPort: %i\n", *port);
			
		/* now install adapter */
		ne2k_setup(*port);
		return;
     	}
     }
     print("NE2K: No network adapters found\n");
}

void ne2k_setup(int ioaddr)
{    
     //init network card
     ne2k_probe(ioaddr);

     //register network card with netBase
     //thread_num netBase = find_ipc_name("NET-base");
     //send_ipc(netBase, 0, NULL, 0, NULL, 0);
}

int ne2k_probe(int ioaddr){
	int i;
	unsigned char SA_prom[32];
	int wordlength = 2;
	outportb(ioaddr + E8390_CMD, 0x21); // stop mode
	outportb(ioaddr + EN0_DCFG, 0x29);    // 0x29 data config reg
	outportb(ioaddr + EN0_RCNTLO, 0x00); // Low
	outportb(ioaddr + EN0_RCNTHI, 0x00); // High
	outportb(ioaddr + EN0_RXCR, 0x3c); // Recieve Register
	outportb(ioaddr + EN0_TXCR, 0x02); // Loop Mode
	outportb(ioaddr + EN0_STARTPG, 0x4c); // start page
	outportb(ioaddr + EN0_BOUNDARY, 0x4c); // boundary
	outportb(ioaddr + EN0_STOPPG, 0x80); // stop page
	outportb(ioaddr + EN0_ISR, 0xff); // interrupt status reg
	outportb(ioaddr + EN0_IMR, 0x0b); // ??
	outportb(ioaddr + E8390_CMD, 0x61); // Page 1 regs
	for(i=8;i<0xf;i++){
		outportb(ioaddr + i, 0xff);
	}
	outportb(ioaddr + 0x07, 0x4d);
	outportb(ioaddr + E8390_CMD, 0x20); // ??
	inportb(ioaddr + 0x0d);
	inportb(ioaddr + 0x0e);
	inportb(ioaddr + 0x0f);
	
	//{
		struct {unsigned char value, offset; } program_seq[] = {
			{E8390_NODMA+E8390_PAGE0+E8390_STOP, E8390_CMD}, // Select page 0
			{0x48,      EN0_DCFG},      // Set byte-wide (0x48) access. 
			{0x00,      EN0_RCNTLO},    // Clear the count regs.
			{0x00,      EN0_RCNTHI},
			{0x08,      EN0_IMR},       // Mask completion irq. 
			{0xFF,      EN0_ISR},
			{E8390_RXOFF, EN0_RXCR},    // 0x20  Set to monitor 
			{E8390_TXOFF, EN0_TXCR},    // 0x02  and loopback mode.
			{32,        EN0_RCNTLO},
			{0x00,      EN0_RCNTHI},
			{0x00,      EN0_RSARLO},    // DMA starting at 0x0000. 
			{0x00,      EN0_RSARHI},
			{E8390_RREAD+E8390_START, E8390_CMD},
		};
		for (i = 0; i < /*sizeof(program_seq)/sizeof(program_seq[0])*/13; i++)
			outportb(ioaddr + program_seq[i].offset,program_seq[i].value);
	//}

	for(i = 0; i < 32; i+=2) {
		SA_prom[i] = inportb(ioaddr + NE_DATAPORT);
		SA_prom[i+1] = inportb(ioaddr + NE_DATAPORT);
		if (SA_prom[i] != SA_prom[i+1])
			wordlength = 1;
	}

	
	if (wordlength == 2) {
	// We must set the 8390 for word mode. 
		outportb(ioaddr,0x26);
		outportb(ioaddr + EN0_DCFG,0x49);
	// We used to reset the ethercard here, but it doesn't seem to be necessary. 
	// Un-double the SA_prom values. 
		for (i = 0; i < 16; i++) {
			print("%x ", SA_prom[i]);
			SA_prom[i] = SA_prom[i+i];
			
		}
	}
	
	outportb(ioaddr , inportb(ioaddr) | E8390_PAGE1 | E8390_NODMA);

	for(i=0;i<6;i++){
		//dev->net.mac[i] = SA_prom[i];
		//print("%x ", SA_prom[i]);
	}/*
	for(i=0;i<6;i++){
		dev->net.broadcast[i] = 0xff;
	}*/
	
	outportb(ioaddr + EN0_TXCR, 0x00);
	outportb(ioaddr,0x00);
	outportb(ioaddr + EN0_DCFG, 0x29);
	return 0; // well i dont know wether it worked or not but hay ill just return 0 anyway
}
