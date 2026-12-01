/*
     File        : file.C

     Author      : Riccardo Bettati
     Modified    : 2021/11/28

     Description : Implementation of simple File class, with support for
                   sequential read/write operations.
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

/*--------------------------------------------------------------------------*/
/* CONSTRUCTOR/DESTRUCTOR */
/*--------------------------------------------------------------------------*/

File::File(FileSystem *_fs, int _id): pos(0), fs_(_fs) {
    Console::puts("Opening file.\n");
	inode = _fs->LookupFile(_id);
}

File::~File() {
    Console::puts("Closing file.\n");
    /* Make sure that you write any cached data to disk. */
    /* Also make sure that the inode in the inode list is updated. */
	fs_->WriteBlock(inode->block_no, this->block_cache);
	fs_->UpdateInode(this->inode); //shouldnt be needed, but just incase...
	fs_->SaveInodes(); 
}

/*--------------------------------------------------------------------------*/
/* FILE FUNCTIONS */
/*--------------------------------------------------------------------------*/

int File::Read(unsigned int _n, char *_buf) {
    Console::puts("reading from file\n");
	if(_n == 0){
		Console::puts("Cannot read 0 bytes, returning early...\n");
	}
	unsigned int end = _n + pos - 1; 
	bool end_runs_over = end > inode->size - 1;
	if(end_runs_over){
		end = inode->size - 1;
		Console::puts("ERROR: end of requested read range = ");
		Console::puti(end); 
		Console::puts(", last valid index = ");
		Console::puti(inode->size - 1); 
		Console::puts("\n");
	}
	int ret = 0; 
	for(unsigned int i = pos;i <= end;i++, ret++){
		_buf[i - pos] = block_cache[i];
	}
	pos += ret;
	return ret;
}

int File::Write(unsigned int _n, const char *_buf) {
    Console::puts("writing to file\n");
    unsigned int cap = SimpleDisk::BLOCK_SIZE;
    unsigned int n = (pos + _n > cap) ? cap - pos : _n;
    for (unsigned int i = 0; i < n; i++) {
        block_cache[pos + i] = _buf[i];
    }
    pos += n;
    if (pos > inode->size){
		inode->size = pos; 
		fs_->UpdateInode(inode);
	}
    // write block_cache back to disk here or in ~File()
    return n;
}

void File::Reset() {
    Console::puts("resetting file\n");
    pos = 0;
}

bool File::EoF() {
    Console::puts("checking for EoF\n");
    return pos >= inode->size;
}
