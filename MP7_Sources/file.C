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
#include "simple_disk.H"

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
	fs_->WriteBlock(inode->block_no, (unsigned char*) this->block_cache);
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
	int ret = 0; 
	int buf_pos = 0;
	while(_n > 0){
		unsigned int end = _n + pos - 1; 
		if(end > SimpleDisk::BLOCK_SIZE - 1){
			end = SimpleDisk::BLOCK_SIZE - 1; 
		}
		if(inode->blocks_used == this->block_no_index + 1){
			if(end > inode->offset) end = inode->offset; 
		}
		for(unsigned int i = pos;i <= end; i++, buf_pos++){ 
			_buf[buf_pos] = data_cache[i]; 
		}
		_n -= (end - pos + 1); 
		ret += (end - pos + 1); 
		if(end == SimpleDisk::BLOCK_SIZE - 1){
			//read new data cache 
			fs_->ReadBlock(block_cache[++block_no_index], data_cache); 
			pos = 0;
		}else pos = end; 
	}
	return ret;
}

int File::Write(unsigned int _n, const char *_buf) {
    Console::puts("writing to file\n");
    unsigned int requested_total = _n; 
	int ret = 0;
	int buf_pos = 0; 
	while(_n > 0){
		unsigned int end = _n + pos - 1;
		if(end > SimpleDisk::BLOCK_SIZE - 1){
			end = SimpleDisk::BLOCK_SIZE - 1;
		}
		
		for(unsigned int i = pos;i <= end; i++, buf_pos++){ 
			data_cache[i] = _buf[buf_pos];
		}
		_n -= (end - pos + 1); 
		ret += end - pos + 1;
		
		fs_->WriteBlock(block_cache[block_no_index], data_cache); 
		if(end == SimpleDisk::BLOCK_SIZE - 1){
			pos = 0;
			block_no_index++;
			if(inode->blocks_used == this->block_no_index + 1){
				if(inode->blocks_used == FileSystem::MAX_BLOCKIDS_PER_BLOCK){
					Console::puts("Attempting to write last ");
					Console::puti(_n); 
					Console::puts(" bytes of "); 
					Console::puti(requested_total);
					Console::puts(" to inode: ");
					Console::puti(inode->id); 
					Console::puts(", failed due to: MAX_FILE_SIZE_EXCEEDED\n");
				}
				unsigned long block = fs_->ReserveFreeBlock();
				block_cache[inode->blocks_used++] = block;
				fs_->WriteBlock(inode->block_no, (unsigned char*) block_cache); 
				this->block_no_index++;
			}
		}else 
			pos = end;
	}
    // write block_cache back to disk here or in ~File()
    return ret;
}

void File::Reset() {
    Console::puts("resetting file\n");
    pos = 0;
}

bool File::EoF() {
    Console::puts("checking for EoF\n");
    return (inode->blocks_used == this->block_no_index + 1) 
		&& (pos >= inode->offset);
}
