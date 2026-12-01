/*
 File: scheduler.C
 
 Author:
 Date  :
 
 */

/*--------------------------------------------------------------------------*/
/* DEFINES */
/*--------------------------------------------------------------------------*/

/* -- (none) -- */

/*--------------------------------------------------------------------------*/
/* INCLUDES */
/*--------------------------------------------------------------------------*/

#include "scheduler.H"
#include "thread.H"
#include "console.H"
#include "utils.H"
#include "assert.H"
#include "nonblocking_disk.H"

/*--------------------------------------------------------------------------*/
/* DATA STRUCTURES */
/*--------------------------------------------------------------------------*/

/* -- (none) -- */

/*--------------------------------------------------------------------------*/
/* CONSTANTS */
/*--------------------------------------------------------------------------*/

/* -- (none) -- */

/*--------------------------------------------------------------------------*/
/* FORWARDS */
/*--------------------------------------------------------------------------*/

/* -- (none) -- */

/*--------------------------------------------------------------------------*/
/* METHODS FOR CLASS   S c h e d u l e r  */
/*--------------------------------------------------------------------------*/

void Scheduler::set_disk(NonBlockingDisk *_d){
	disk = _d; 
}

Scheduler::Scheduler() {
	head = tail = nullptr; 
	zombie_head = zombie_tail = nullptr;
	Console::puts("Scheduler invoked"); 
}

void Scheduler::yield() {
	for(;;){
		if(disk){
			Thread *t = disk->get_ready_thread();
			if(t) { 
				if(t != Thread::CurrentThread()) Thread::dispatch_to(t); 
				return; 
			}
		}
		if(head == nullptr){
			if(disk && disk->has_waiters()){
				continue;
			} else { 
				Console::puts("Cannot yield when ready queue is empty and there are no waiting disk threads...\n"); 
				return; 
			}
		}
		Thread* target = head; 
		head = head->next;
		if(head == nullptr){
			//queue is now empty... 
			tail = nullptr; 
		}
		target->next = nullptr; //clear since it has been popped off queue 
		Console::puts("Dispatching to target: ");
		Console::puti(target->ThreadId()); 
		Console::puts("\n"); 
		Thread::dispatch_to(target); 
		return;
	}
}

void Scheduler::resume(Thread * _thread) {
	if(head == nullptr){
		_thread->next = nullptr;
		head = tail = _thread; 
	}else{
		_thread->next = nullptr; 
		tail->next = _thread;
		tail = tail->next; 
	}
	Console::puts("Resuming thread: ");
	Console::puti(_thread->ThreadId()); 
	Console::puts("\n");
	//pull from zombie queue, delete stack, delete thread 
	while(zombie_head != nullptr && zombie_head != Thread::CurrentThread()){
		Thread* tmp = zombie_head->next; 
		zombie_head->next = nullptr; 
		delete zombie_head;
		zombie_head = tmp; 
	}
	if(zombie_head == nullptr) zombie_tail = nullptr; 
}

void Scheduler::add(Thread * _thread) {
	resume(_thread); 
}

void Scheduler::terminate(Thread * _thread) {
	//reject nullptr thread 
	if(_thread == nullptr){
		Console::puts("Cannot terminate null thread\n");
		return;
	}
	Console::puts("Trying to terminate thread: ");
	Console::puti(_thread->ThreadId());
	Console::puts("\n");
	bool found = false; 
	Thread* prev = nullptr; 
	Thread* dummy = head; 

	//find in queue
	while(dummy != nullptr && !found){
		Console::puts("Walking through linked list... found thread: ");
		Console::puti(dummy->ThreadId());
		Console::puts("\n");
		if(_thread == dummy){
			Console::puts("match!\n"); 
			found = true;
			break;
		}
		prev = dummy; 
		dummy = dummy->next; 
	}
	//delete from queue
	if(!found && _thread != Thread::CurrentThread()){
		Console::puts("Did not find target thread, failed to terminate...\n");
		return; }
	Thread* next = _thread->next;
	if(found){
		if(_thread == tail) tail = prev; 
		if(prev == nullptr) 
			head = next; 
		else
			prev->next = next;
	}

	//park it on a zombie queue 
	if(zombie_head == nullptr){
		_thread->next = nullptr;
		zombie_head = zombie_tail = _thread; 
		return; 
	}
	_thread->next = nullptr; 
	zombie_tail->next = _thread;
	zombie_tail = zombie_tail->next; 
}
