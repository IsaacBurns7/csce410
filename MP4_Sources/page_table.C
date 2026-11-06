#include "assert.H"
#include "exceptions.H"
#include "console.H"
#include "paging_low.H"
#include "page_table.H"

PageTable * PageTable::current_page_table = nullptr;
unsigned int PageTable::paging_enabled = 0;
ContFramePool * PageTable::kernel_mem_pool = nullptr;
ContFramePool * PageTable::process_mem_pool = nullptr;
unsigned long PageTable::shared_size = 0;
unsigned long PageTable::vm_pool_count = 0;  
VMPool * PageTable::vm_pools[PageTable::MAX_POOLS];

void PageTable::init_paging(ContFramePool * _kernel_mem_pool,
                            ContFramePool * _process_mem_pool,
                            const unsigned long _shared_size)
{
	//initialize member variables
	kernel_mem_pool = _kernel_mem_pool; 
	process_mem_pool = _process_mem_pool; 
	shared_size = _shared_size;
	Console::puts("Paging initialized\n"); 
}

PageTable::PageTable()
{
	assert(kernel_mem_pool != nullptr);
	assert(process_mem_pool != nullptr);
	// Page directory from process pool (paging is OFF, so physical pointers are valid here)
	unsigned long PDE_frame = process_mem_pool->get_frames(1);
	assert(PDE_frame != 0);
	page_directory = (unsigned long*)(PDE_frame * PAGE_SIZE);

	// Page tables for the shared (identity-mapped) region
	unsigned long pages_needed = shared_size / PAGE_SIZE;
	unsigned long PTs_needed   = pages_needed / ENTRIES_PER_PAGE;
	assert(PTs_needed < ENTRIES_PER_PAGE - 1);                 // leave room for recursive entry

	unsigned long PT_frame_base = process_mem_pool->get_frames(PTs_needed);
	assert(PT_frame_base != 0);

	for (unsigned long i = 0; i < PTs_needed; i++) {
		unsigned long * pt = (unsigned long*)((PT_frame_base + i) * PAGE_SIZE);   // physical

		//fill identity mappings 
		for (unsigned long j = 0; j < ENTRIES_PER_PAGE; j++)
			pt[j] = ((i * ENTRIES_PER_PAGE + j) * PAGE_SIZE) | 0x3;           // present | R/W

		page_directory[i] = ((PT_frame_base + i) * PAGE_SIZE) | 0x3;
	}

	// Remaining PDEs: not present, R/W  (stop before 1023)
	for (unsigned long i = PTs_needed; i < ENTRIES_PER_PAGE - 1; i++)
		page_directory[i] = 0x2;

	// recursive entry set last, cannot be overwritten
	page_directory[ENTRIES_PER_PAGE - 1] = (PDE_frame * PAGE_SIZE) | 0x3;

	Console::puts("Initialized page table\n");
}


void PageTable::load()
{
	write_cr3((unsigned long)page_directory); 
	current_page_table = this; 
    Console::puts("Loaded page table\n");
}

void PageTable::enable_paging()
{
	write_cr0(read_cr0() | 0x80000000);
	paging_enabled = 1;
    Console::puts("Enabled paging\n");
}

void PageTable::handle_fault(REGS * _r)
{
	unsigned long addr = read_cr2(); 
	PageTable *pt = current_page_table; 
	//if page is present => protection fault => error 
	if(_r->err_code & 0x1){
		Console::puts("Protection fault\n");
		assert(false); 
	}
	//find vm pool this addr belongs to
	if(pt->vm_pool_count > 0){
		bool legit = false;
        for (unsigned int i = 0; i < pt->vm_pool_count; i++) {
            if (pt->vm_pools[i]->is_legitimate(addr)) { legit = true; break; }
        }
		//if not valid address of one of the vm pools, fail via segfault 
        if (!legit) {
            Console::puts("Segmentation fault: illegitimate address\n");
            assert(false);
        }
	}
	 
	//check pde via pde_addr 
    unsigned long * pde = pt->PDE_address(addr);
    if (!(*pde & 0x1)) {
		//allocate ptp and link to pde 
        unsigned long frame = process_mem_pool->get_frames(1);
        assert(frame != 0);
        *pde = (frame * PAGE_SIZE) | 0x3;                       // present | R/W

		//get base of new page table, not the specific page table entry  
        unsigned long * new_pt = pt->PTE_address(addr & 0xFFC00000);
        for (int i = 0; i < 1024; i++)
            new_pt[i] = 0x2;                                    // not present, R/W
    }

	//check pte via pte_addr 
    unsigned long * pte = pt->PTE_address(addr);
    if (!(*pte & 0x1)) {
		//allocate page and link to pte
        unsigned long frame = process_mem_pool->get_frames(1);
        assert(frame != 0);
        *pte = (frame * PAGE_SIZE) | 0x3;                       // present | R/W
    }
    Console::puts("handled page fault\n");
}

unsigned long* PageTable::PDE_address(unsigned long addr){
	//addr is [x][y][offset] 
	//addr needs to be [1023][1023][x][00] 
	unsigned long PDE_addr = addr >> 22 << 2; //last 12 bits are [x][00] 
	PDE_addr = PDE_addr | (0x3FF << 22); //first 10 bits are 1023 
	PDE_addr = PDE_addr | (0x3FF << 12); //bits 11...20 are 1023
	return (unsigned long*)PDE_addr; //*PDE_addr goes through the MMU 
}

unsigned long* PageTable::PTE_address(unsigned long addr){
	//addr is [x][y][offset] 
	//addr needs to be [1023][x][y][00] 
	unsigned long PTE_addr = addr >> 12 << 2; //last 22 bits are [x][y][00] 
	PTE_addr = PTE_addr | (0x3FF << 22); //first 10 bits are 1023 
	return (unsigned long*)PTE_addr; //*PDE_addr goes through the MMU 
}

void PageTable::register_pool(VMPool * _vm_pool)
{
	//add to array 
	if(vm_pool_count == MAX_POOLS){
		Console::puts("failed to register VM pool, max pools exceeded...\n"); 
		assert(false); 
	}
	vm_pools[vm_pool_count++] = _vm_pool; 
    Console::puts("registered VM pool\n");
}

void PageTable::free_page(unsigned long _page_no)
{
    unsigned long addr = _page_no * PAGE_SIZE;

    // No page table for this 4MB region -> page was never mapped.
    unsigned long * pde = PDE_address(addr);
    if (!(*pde & 0x1))
        return;

    // Page never faulted in -> nothing to free.
    unsigned long * pte = PTE_address(addr);
    if (!(*pte & 0x1))
        return;
    unsigned long frame_no = (*pte & 0xFFFFF000) / PAGE_SIZE;
    *pte = 0x2;                    // invalidate: not present, R/W
    write_cr3(read_cr3());  //flush tlb
	ContFramePool::release_frames(frame_no);
    Console::puts("freed page\n");
}
