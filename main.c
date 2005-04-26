// NE2k (main glue of driver also interface to net)

#include "os.h"
#include "diag.h"
#include "io.h"
#include "string.h"
#include "malloc.h"
#include "main.h"
#include "threads.h"

struct net_dev *dev;

void entry(void){
	u32 code;
	thread_num sender;
	dev = malloc(sizeof(struct net_dev));
	memset(dev, 0, sizeof(struct net_dev)); // priv starts unset
	dev->ioaddr = 0;
	if(!ne_probe(dev)){
		dprintf("No NE2k found\n");
		return;
	}

	// Without an IRQ there is nothing to wait for (waiting for IRQ 0 returns at once)
	if(dev->irq != 0)
		create_thread(interrupt_handler,1024,"pi",dev,dev->irq);

	// start sending/recving packets

	do {
		receive_ipc(&sender,&code,NULL,0,NULL,0); // nothing to do here yet (blocks, rather than yielding)
	} while(1);
}
