#include "loader.h"

Elf32_Ehdr *ehdr;
Elf32_Phdr *phdr;
int fd;

void* virtual_mem;

/*
 * release memory and other cleanups
 */
void loader_cleanup() {
  free(ehdr);
  free(phdr);
  close(fd);
}

/*
 * Load and run the ELF executable file
 */
void load_and_run_elf(char* exe) {
  fd = open(exe, O_RDONLY);
  
  //Case: if fd is less than 0, the file could not be opened
  if(fd<0){
    perror("File cannot be opened");
    exit(1);
  }

  //Move the file reading position to the beginning
  lseek(fd,0,SEEK_SET);

  //allocate memory to store the elf header
  ehdr=(Elf32_Ehdr*)malloc(sizeof(Elf32_Ehdr));

  //Case memory allocation failed, so ehdr is NULL
  if(ehdr==NULL){
    perror("Dynamic Memory allocation for ehdr could not be done");
    exit(1);
  }

  //Case- when the ehdr is not completely read or is faualty
  if(read(fd,ehdr,sizeof(Elf32_Ehdr)) != sizeof(Elf32_Ehdr)){
    perror("Incomplete faulty ehdr");
    exit(1);
  }

  //Case- the no. of program headers are 0
  if(ehdr->e_phnum== 0){
    perror("No entries in Program Header");
    exit(1);
  }


  //Allocate memory for phdr dynamically
  phdr= (Elf32_Phdr*)malloc(sizeof(Elf32_Phdr));
  
  //Case- memory could not be allocated for phdr
  if(phdr== NULL){
    perror("Dynamic memory allocation for phdr could not be done");
    exit(1);
  }

  //initially start pointer(takes no argument ie void and returns int values),initially pointing to NULL
  int(*_start)(void)= NULL;
  
  //2. Iterate through the PHDR table
  for(int i = 0; i < ehdr->e_phnum; i++){
    lseek(fd,ehdr->e_phoff+i*(sizeof(Elf32_Phdr)),SEEK_SET);
    
    //Case- while reader the prog header,if it is faulty,then exit
    if(read(fd,phdr,sizeof(Elf32_Phdr))!= sizeof(Elf32_Phdr)){
      perror("Faulty Phdr");
      exit(1);
    }

    //find the section of PT_LOAD type that contains the address of the entry point method in fib.c
    if(phdr->p_type == PT_LOAD 
        && phdr->p_vaddr <= ehdr->e_entry
        && phdr->p_vaddr + phdr->p_memsz >= ehdr->e_entry){

          // 3. Allocate memory of the size "p_memsz" using mmap function
          virtual_mem=mmap(NULL, phdr->p_memsz, PROT_READ|PROT_WRITE|PROT_EXEC, MAP_ANONYMOUS|MAP_PRIVATE, 0, 0);
          

          if(virtual_mem == MAP_FAILED){
            perror("mmap map failed");
            exit(1);
          }

          //copy the segment content containing the entry point
          lseek(fd,phdr->p_offset,SEEK_SET);
          
          if(read(fd,virtual_mem,phdr->p_memsz) != phdr->p_memsz){
            perror("Segment data could not be copied");
            exit(1);
          }
          int8_t* entrypoint = (uint8_t*) virtual_mem + ehdr->e_entry - phdr->p_vaddr; // 4. Branch to the entry point address of the newly loaded segment
			    _start = (int(*)(void))entrypoint;  // 5. Convert the entry address into a function pointer corresponding to fib.c's "_start" function
        	  break;
      }
  }
  if (_start == NULL){
		perror("could not find entrypoint segment");
		exit(1);
	}
  int result = _start();
  printf("User _start return value = %d\n",result);
  munmap(virtual_mem, phdr->p_memsz);
}
