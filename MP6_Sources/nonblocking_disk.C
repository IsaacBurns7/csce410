/*
     File        : nonblocking_disk.c

     Author      : 
     Modified    : 

     Description : 

*/

/*--------------------------------------------------------------------------*/
/* DEFINES */
/*--------------------------------------------------------------------------*/

    /* -- (none) -- */

/*--------------------------------------------------------------------------*/
/* INCLUDES */
/*--------------------------------------------------------------------------*/

#include "assert.H"
#include "utils.H"
#include "console.H"
#include "nonblocking_disk.H"
#include "system.H"

/*--------------------------------------------------------------------------*/
/* CONSTRUCTOR */
/*--------------------------------------------------------------------------*/

NonBlockingDisk::NonBlockingDisk(unsigned int _size) 
  : SimpleDisk(_size), head(0), tail(0) {
}

void NonBlockingDisk::wait_while_busy(){
	while(is_busy()){
		bool was_enabled = Machine::interrupts_enabled();
		if (was_enabled) Machine::disable_interrupts();
		//put Thread::CurrentThread() on disk's wait queue, then SYSTEM_SCHEDULER->yield() 
		Thread* cur = Thread::CurrentThread();
		cur->next = 0;
		if(head == 0) 	{ head = tail = cur; }
		else 			{ tail->next = cur; tail = cur; }
		System::SCHEDULER->yield();
		if(was_enabled) Machine::enable_interrupts();
	}
}

Thread* NonBlockingDisk::get_ready_thread(){ 
	if(head == 0 || is_busy()) return 0;
	Thread *t = head; 
	head = head->next; 
	if(head == 0) tail = 0;
	t->next = 0;
	return t; 
}

bool NonBlockingDisk::has_waiters() {
    return head != 0;
}
