#include "types.h"
#include "os.h"
#include "io.h"
#include "main.h"
#include "diag.h"

void interrupt_handler(struct net_dev *dev,int irq){ // more work needed (in the morning)
	u8 s;
	do {
		wait_for_irq(irq);
		s = inportb(dev->ioaddr + EN0_ISR);
		dprintf("NE2k generated an interrupt with ISR = 0x%x\n",s);
		// (acknowledged, or the card would interrupt again at once, for ever)
		outportb(dev->ioaddr + EN0_ISR, s);
		// what now .... ??
	}while(1);
}
