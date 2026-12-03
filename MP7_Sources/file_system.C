/*
     File        : file_system.C

     Author      : Riccardo Bettati
     Modified    : 2021/11/28

     Description : Implementation of simple File System class.
                   Has support for numerical file identifiers.
 */

/*--------------------------------------------------------------------------*/
/* DEFINES */
/*--------------------------------------------------------------------------*/

    /* -- (none) -- */

/*--------------------------------------------------------------------------*/
/* INCLUDES */
/*--------------------------------------------------------------------------*/

#include "assert.H"
#include "console.H"
#include "file.H"
#include "file_system.H"
#include "simple_disk.H"

/*--------------------------------------------------------------------------*/
/* CLASS Inode */
/*--------------------------------------------------------------------------*/

/* You may need to add a few functions, for example to help read and store 
   inodes from and to disk. */

/*--------------------------------------------------------------------------*/
/* CLASS FileSystem */
/*--------------------------------------------------------------------------*/

/*--------------------------------------------------------------------------*/
/* CONSTRUCTOR */
/*--------------------------------------------------------------------------*/

FileSystem::FileSystem() {
    Console::puts("In file system constructor.\n");
	this->size = 0; 
	this->inodes = new Inode[MAX_INODES]; //all default-initialized 
	this->free_blocks = new unsigned char[SimpleDisk::BLOCK_SIZE]; //1 free-block block
}

FileSystem::~FileSystem() {
    Console::puts("unmounting file system\n");
    /* Make sure that the inode list and the free list are saved. */
	SaveInodes(); 
	SaveFreelist(); 
}


/*--------------------------------------------------------------------------*/
/* FILE SYSTEM FUNCTIONS */
/*--------------------------------------------------------------------------*/

//private ones 
short FileSystem::GetFreeInode(){
	for(short i = 0;i < MAX_INODES;i++){
		if(inodes[i].id == Inode::INVALID_ID) return i; 
	}
	return -1; 
}
int FileSystem::GetFreeBlock(){
	for(int i = 0;i < SimpleDisk::BLOCK_SIZE; i++){
		if(free_blocks[i] == 0) return i;  
	}
	return -1; 
}

int FileSystem::ReserveFreeBlock(){
	for(int i = 0;i < SimpleDisk::BLOCK_SIZE; i++){
		if(free_blocks[i] == 0) return i;
		free_blocks[i] = 1;
	}
	return -1; 
}

bool FileSystem::UpdateInode(Inode* inode){ //find via id, update Inode in Inode list 
	for(short i = 0;i < MAX_INODES;i++){
		if(inodes[i].id == inode->id){
			inodes[i] = *inode;
			return true; 
		}
	}
	return false; 
}

/*--------------------------------------------------------------------------*/
/* helpers */
/*--------------------------------------------------------------------------*/

bool FileSystem::WriteBlock(unsigned long block_no, unsigned char* buf) {
    if (disk == nullptr) return false;
	//ensure this block is not in freelist, OR reserve this block in freelist if not found
    disk->write(block_no, buf);
    return true;
}

bool FileSystem::ReadBlock(unsigned long block_no, unsigned char* buf) {
    if (disk == nullptr) return false;
    disk->read(block_no, buf);
    return true;
}

bool FileSystem::SaveInodes() {                  // inode list -> block 0
    return WriteBlock(0, (unsigned char*) inodes);
}

bool FileSystem::SaveFreelist() {                // free list -> block 1
    return WriteBlock(1, free_blocks);
}

/*--------------------------------------------------------------------------*/
/* public */
/*--------------------------------------------------------------------------*/

bool FileSystem::Mount(SimpleDisk * _disk) {
    Console::puts("mounting file system from disk\n");
    disk = _disk;
    if (!ReadBlock(0, (unsigned char*) inodes)) return false;
    if (!ReadBlock(1, free_blocks))             return false;
    return true;
}

bool FileSystem::Format(SimpleDisk * _disk, unsigned int _size) { // static
    Console::puts("formatting disk\n");
    Inode* new_inodes = new Inode[MAX_INODES];   // ctor -> id = INVALID_ID
    unsigned char* fl = new unsigned char[SimpleDisk::BLOCK_SIZE];

    unsigned int n_blocks = _size / SimpleDisk::BLOCK_SIZE;
    for (unsigned int i = 0; i < SimpleDisk::BLOCK_SIZE; i++) {
        // blocks past the end of the disk are permanently "used"
        fl[i] = (i < n_blocks) ? 0 : 1;
    }
    fl[0] = 1;   // inode list
    fl[1] = 1;   // free list

    _disk->write(0, (unsigned char*) new_inodes);
    _disk->write(1, fl);

    delete[] new_inodes;
    delete[] fl;
    return true;
}

Inode * FileSystem::LookupFile(int _file_id) {
    Console::puts("looking up file with id = "); Console::puti(_file_id); Console::puts("\n");
    for (short i = 0; i < MAX_INODES; i++) {
        if (inodes[i].id == _file_id) return &inodes[i];
    }
    return nullptr;
}

bool FileSystem::CreateFile(int _file_id) {
    Console::puts("creating file with id:"); Console::puti(_file_id); Console::puts("\n");
    if (LookupFile(_file_id) != nullptr) {
        Console::puts("ERROR: file already exists\n");
        return false;
    }

    short ino = GetFreeInode();
    int   blk = GetFreeBlock();
    if (ino < 0 || blk < 0) {
        Console::puts("ERROR: no free inode or block\n");
        return false;
    }
	
	unsigned char* block_list = new unsigned char[SimpleDisk::BLOCK_SIZE]; 
	memset(block_list, 0, SimpleDisk::BLOCK_SIZE); 
	disk->write(blk, block_list);  
	delete[] block_list;

    inodes[ino].id       = _file_id;
    inodes[ino].block_no = blk;
    inodes[ino].blocks_used = 0;
	inodes[ino].offset = 0;
    free_blocks[blk]     = 1;          // GetFreeBlock doesn't mark it

    return SaveInodes() && SaveFreelist();
}

bool FileSystem::DeleteFile(int _file_id) {
    Console::puts("deleting file with id:"); Console::puti(_file_id); Console::puts("\n");
    Inode* node = LookupFile(_file_id);
    if (node == nullptr) {
        Console::puts("ERROR: file does not exist\n");
        return false;
    }
	
	unsigned long* blocks = new unsigned long[node->blocks_used]; 
	disk->read(node->block_no, (unsigned char*) blocks);
	for(int i = 0;i < node->blocks_used;i++){
		if(blocks[i] == 0) break; 
		free_blocks[blocks[i]] = 0;
	}
	
    free_blocks[node->block_no] = 0;
    node->id       = Inode::INVALID_ID;
    node->block_no = 0;
    node->blocks_used = 0;
	node->offset = 0;

    return SaveInodes() && SaveFreelist();
}
