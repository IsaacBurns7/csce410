/*
	File: file_system.H

	Author: R. Bettati
			Department of Computer Science
			Texas A&M University
	Date  : 24/11/22

	Description: Simple File System.


*/

#ifndef _FILE_SYSTEM_H_ // include file only once
#define _FILE_SYSTEM_H_

/*--------------------------------------------------------------------------*/
/* DEFINES */
/*--------------------------------------------------------------------------*/

/* -- (none) -- */

/*--------------------------------------------------------------------------*/
/* INCLUDES */
/*--------------------------------------------------------------------------*/

#include "simple_disk.H"

/*--------------------------------------------------------------------------*/
/* FORWARDS */
/*--------------------------------------------------------------------------*/

class FileSystem;

/*--------------------------------------------------------------------------*/
/* DATA STRUCTURES */
/*--------------------------------------------------------------------------*/

class Inode
{
	friend class FileSystem; // The inode is in an uncomfortable position between
	friend class File;       // File System and File. We give both full access
	// to the Inode.
	static constexpr long INVALID_ID = 0; 
	Inode(){ id = INVALID_ID; }
private:
	long id; // File "name"
	/* You will need additional information in the inode, such as allocation
	   information. */
	unsigned long block_no;
	int blocks_used; //cannot be > 128 
	short offset;
};

/* How to extend to 64kB 
 * option 1: 2^16 / 2^9 = 2^7 = 128 block numbers per inode 
 * option 2: linked list for each block number, up to 128, each node has a size
 */

/*--------------------------------------------------------------------------*/
/* FORWARD DECLARATIONS */
/*--------------------------------------------------------------------------*/

/* (none) */

/*--------------------------------------------------------------------------*/
/* F i l e S y s t e m  */
/*--------------------------------------------------------------------------*/

class FileSystem
{

	friend class Inode;
	friend class File;
private:
	/* -- DEFINE YOUR FILE SYSTEM DATA STRUCTURES HERE. */

	using BlockID = unsigned long; 
	SimpleDisk* disk;
	unsigned int size;

	static constexpr unsigned int MAX_INODES = SimpleDisk::BLOCK_SIZE / sizeof(Inode);
	static constexpr unsigned int MAX_BLOCKIDS_PER_BLOCK = SimpleDisk::BLOCK_SIZE / sizeof(BlockID);  
	/* Just as an example; you can store MAX_INODES in a single INODES block */

	Inode* inodes; 
	/* The inode list */

	unsigned char* free_blocks;
	/* The free-block list. You may want to implement the "list" as a bitmap.
	   Feel free to use an unsigned char to represent whether a block is free or not;
	   no need to go to bits if you don't want to.
	   If you reserve one block to store the "free list", you can handle a file system up to
	   256kB. (Large enough for a proof of concept.) */
//The returned data is the free index 
	short GetFreeInode(); 
	int GetFreeBlock();
	int ReserveFreeBlock();
	   /* It may be helpful to two functions to hand out free inodes in the inode list and free
		  blocks. These functions also come useful to class Inode and File. 
	   */
	bool UpdateInode(Inode* inode); //find via id, update Inode in Inode list 
public:
	FileSystem();
	/* Just initializes local data structures. Does not connect to disk yet. */

	~FileSystem();
	/* Unmount file system if it has been mounted. */

	bool Mount(SimpleDisk* _disk);
	/* Associates this file system with a disk. Limit to at most one file system per disk.
	   Returns true if operation successful (i.e. there is indeed a file system on the disk.) */

	static bool Format(SimpleDisk* _disk, unsigned int _size);
	/* Wipes any file system from the disk and installs an empty file system of given size. */

	Inode* LookupFile(int _file_id);
	/* Find file with given id in file system. If found, return its inode.
		 Otherwise, return null. */

	bool CreateFile(int _file_id);
	/* Create file with given id in the file system. If file exists already,
	   abort and return false. Otherwise, return true. */

	bool DeleteFile(int _file_id);
	/* Delete file with given id in the file system; free any disk block occupied by the file. */
	bool SaveInodes(); //write inodelist to block 0
	bool SaveFreelist(); //write freelist to block 1
	bool WriteBlock(unsigned long block_no, unsigned char* buf); //buf is 512 chars (can we assert that buf is of size "SimpleDisk::BLOCK_SIZE" ?? 
	bool ReadBlock(unsigned long block_no, unsigned char* buf); //buf is 512 chars 
	
};
#endif
