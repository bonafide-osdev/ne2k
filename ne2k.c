//ne2k.c
//ne2000 network driver

#include "os.h"
#include "diag.h"
#include "io.h"

#define NE_CMD          0x00
#define NE_DATAPORT     0x10    /* NatSemi-defined port window offset. */
#define NE_RESET        0x20    /* Issue a read to reset, a write to clear. */
#define NE_IO_EXTENT    0x30

#define NE1SM_START_PG  0x20    /* First page of TX buffer */
#define NE1SM_STOP_PG   0x40    /* Last page +1 of RX ring */
#define NESM_START_PG   0x40    /* First page of TX buffer */
#define NESM_STOP_PG    0x80    /* Last page +1 of RX ring */

//ne2k search ports
int ne_ports[] = { 0x300, 0x280, 0x320, 0x340, 0x360, 0};

//prototypes
void ne2k_detect(void);
void ne2k_setup(int ioaddr);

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
     (void)ioaddr; // not used yet
     thread_num netBase = find_ipc_name("netbase");
     
     //register network card with netBase
     send_ipc(netBase, 0, NULL, 0, NULL, 0);
}
