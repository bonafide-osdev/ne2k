#include "types.h"
#include "os.h"
#include "io.h"
#include "main.h"

/*
void ne_reset(struct net_dev *dev){
	int tmp = inb_p(dev->ioaddr + NE_RESET);
	
	ei_status.txing = 0;

	outb_p(dev->ioaddr + NE_RESET , tmp);

}
*/

int pc_2_ne(struct net_dev *dev, int count , char *buf, const int start_page){
	int i;


	// round the count up for word writing
	if(ei_status.word16 && (count & 0x01))
		count++;

	if(ei_status.dmaing){
		return -1;
	}

	ei_status.dmaing |= 0x02;

	// force change to page 1
	outb_p(dev->ioaddr + NE_CMD, E8390_PAGE0 + E8390_START + E8390_NODMA);

	outb_p(dev->ioaddr + EN0_RCNTLO , count & 0xff);
	outb_p(dev->ioaddr + EN0_RCNTHI , count >> 8);
	outb_p(dev->ioaddr + EN0_RSARLO , 0x00);
	outb_p(dev->ioaddr + EN0_RSARHI , start_page);
	
	outb_p(dev->ioaddr + NE_CMD , E8390_RWRITE + E8390_START);
	if(ei_status.word16){
		//outsw(dev->ioaddr + NE_DATAPORT, buf, count >> 1);
		for(i=0;i<count;i+=2){
			outportw(dev->ioaddr + NE_DATAPORT, (unsigned short)((buf[i] << 8) + buf[i+1]));
		}
	}else{
		//outsb(dev->ioaddr + NE_DATAPORT, buf, count);
		for(i=0;i<count;i++){
			outportb(dev->ioaddr + NE_DATAPORT, buf[i]);
		}
	}

	ei_status.dmaing &= ~0x02;
	return count;
}

// int ne_2_pc( ill work on her in the morning

int ne_send(struct net_dev *dev, int count , char *buf){
	u8 s;
	int rc;

	while((s = inportb(dev->ioaddr)) & E8390_TRANS){
		i_give_up(); // wait a little while
	}

	if((rc = pc_2_ne(dev,count,buf,0x40 << 8))!=-1){
		outb_p(dev->ioaddr + EN0_TPSR , 0x40);
		outb_p(dev->ioaddr + EN0_TCNTLO , count & 0xff);
		outb_p(dev->ioaddr + EN0_TCNTHI , count >> 8);
		outb_p(dev->ioaddr , E8390_START + E8390_TRANS + E8390_NODMA);
	}
	return rc;
}
