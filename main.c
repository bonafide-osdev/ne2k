// NE2k (main glue of driver also interface to net)

#include "os.h"
#include "diag.h"
#include "io.h"
#include "string.h"
#include "malloc.h"
#include "main.h"
#include "threads.h"

struct net_dev *dev;

static void test_irq(int irq){
	wait_for_irq(irq);
}

void entry(void){
	u32 code;
	thread_num sender;
	dev = malloc(sizeof(struct net_dev));
	memset(dev, 0, sizeof(struct net_dev)); // priv starts unset
	dev->ioaddr = 0;
	create_thread(test_irq,1024,"i",10);
	if(!ne_probe(dev)){
		dprintf("No NE2k found\n");
		return;
	}

	// The probe can't find the IRQ (the kernel doesn't record the last one
	// any more): 10 is assumed (svn r754 always used it)
	if(dev->irq == 0)
		dev->irq = 10;
	create_thread(interrupt_handler,1024,"pi",dev,dev->irq);

	// start sending/recving packets
	// (a test: 100 bytes of 0xFF)
	char *test = malloc(100);
	if(test != NULL){
		memset(test, 0xFF, 100);
		ne_send(dev,100,test);
		free(test);
	}
	do {
		receive_ipc(&sender,&code,NULL,0,NULL,0); // nothing to do here yet (blocks, rather than yielding)
	} while(1);
}
