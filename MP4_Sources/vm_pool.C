/*
 File: vm_pool.C
 
 Author:
 Date  : 2024/09/20
 
 */

/*--------------------------------------------------------------------------*/
/* DEFINES */
/*--------------------------------------------------------------------------*/

/* -- (none) -- */

/*--------------------------------------------------------------------------*/
/* INCLUDES */
/*--------------------------------------------------------------------------*/

#include "vm_pool.H"
#include "console.H"
#include "utils.H"
#include "assert.H"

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
/* METHODS FOR CLASS   V M P o o l */
/*--------------------------------------------------------------------------*/

VMPool::VMPool(unsigned long  _base_address,
               unsigned long  _size,
               ContFramePool *_frame_pool,
               PageTable     *_page_table)
	: base_address(_base_address),
	  size(_size),
	  frame_pool(_frame_pool),
	  page_table(_page_table),
	  n_free(0),
	  n_alloc(0)
{
	assert(_base_address != 0);                              // 0 is allocate()'s failure value
	assert(_base_address % Machine::PAGE_SIZE == 0);
	assert(_size % Machine::PAGE_SIZE == 0);
	assert(_size / Machine::PAGE_SIZE > METADATA_PAGES);
	assert(_frame_pool != nullptr && _page_table != nullptr);
	// Metadata arrays sit at the start of the pool (not touched yet)
	free_regions  = (Region *) base_address;
	alloc_regions = free_regions + MAX_REGIONS;
    
	// must register before touching any pages. the first write below will fault, and page fault handler must find this pool to handle it.
	page_table->register_pool(this);
	
	// no allocations, one free region
	free_regions[0].base_page = base_address / Machine::PAGE_SIZE + METADATA_PAGES;
	free_regions[0].n_pages   = size / Machine::PAGE_SIZE - METADATA_PAGES;
	n_free = 1;
	Console::puts("Constructed VMPool object.\n");
}

unsigned long VMPool::allocate(unsigned long _size) {
	if (_size == 0)
		return 0;
	// Round up to whole pages
	unsigned long n_pages = (_size + Machine::PAGE_SIZE - 1) / Machine::PAGE_SIZE;

	// Allocated list full -> can't track another region
	if (n_alloc >= MAX_REGIONS) {
		Console::puts("VMPool::allocate: allocated-region list full\n");
		return 0;
	}

	// First fit over free regions
	for (unsigned long i = 0; i < n_free; i++) {
		if (free_regions[i].n_pages < n_pages)
			continue;

		unsigned long start_page = free_regions[i].base_page;

		if (free_regions[i].n_pages == n_pages) {
			// Exact fit: swap and remove with last free region 
			free_regions[i] = free_regions[--n_free];
		} else {
			// Split: shrink in place by carving from the front 
			free_regions[i].base_page += n_pages;
			free_regions[i].n_pages   -= n_pages;
		}

		alloc_regions[n_alloc].base_page = start_page;
		alloc_regions[n_alloc].n_pages = n_pages;
		n_alloc++;

		Console::puts("Allocated region of memory.\n");
		return start_page * Machine::PAGE_SIZE;
	}
	Console::puts("VMPool::allocate: no free region large enough\n");
	return 0;
}

void VMPool::release(unsigned long _start_address) {
	unsigned long start_page = _start_address / Machine::PAGE_SIZE; //

	// Find the allocated region by exact base match
	unsigned long i = 0;
	while (i < n_alloc && alloc_regions[i].base_page != start_page)
		i++;
	if (i == n_alloc) {
		Console::puts("VMPool::release: address is not the start of an allocated region\n");
		assert(false);
	}
	
	// Free list full -> can't record the region because we have no coalescing yet 
	if (n_free >= MAX_REGIONS) {
		Console::puts("VMPool::release: free-region list full\n");
		assert(false);
	}
	Region r = alloc_regions[i];

	// Release backing frames via the page table, not via frame_pool, 
	// because only the page table can translate virtual memory to physical 
	for (unsigned long p = 0; p < r.n_pages; p++)
		page_table->free_page(r.base_page + p);

	// Swap and remove from allocated list 
	alloc_regions[i] = alloc_regions[--n_alloc];

	// Move region to free list without coalescing 
	free_regions[n_free++] = r;

	Console::puts("Released region of memory.\n");
}

bool VMPool::is_legitimate(unsigned long _address) {
	//Outside this pool entirely
	if (_address < base_address || _address >= base_address + size)
		return false;

	unsigned long page = _address / Machine::PAGE_SIZE;
	unsigned long base_page = base_address / Machine::PAGE_SIZE;

	// Metadata page(s) are always legitimate. 
	if (page < base_page + METADATA_PAGES)
		return true;

	// Check if address is inside a currently allocated region
	for (unsigned long i = 0; i < n_alloc; i++) {
		if (page >= alloc_regions[i].base_page &&
		    page <  alloc_regions[i].base_page + alloc_regions[i].n_pages)
			return true;
	}

	return false;
}

