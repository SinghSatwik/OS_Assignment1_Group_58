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
  
  //Case- if fd is less than 0, the file could not be opened
  if(fd<0){
    perror("File cannot be opened");
    exit(1);
  }

  //start reading from the beginning of the file
  lseek(fd,0,SEEK_SET);

  //allocate memory to store the elf header
  ehdr=(Elf32_Ehdr*)malloc(sizeof(Elf32_Ehdr));

  //Case- memory allocation failed ie ehdr is NULL
  if(ehdr==NULL){
    perror("Dynamic Memory allocation for ELF header failed");
    exit(1);
  }

  //Case- when the ehdr is not completely read or is faualty
  if(read(fd,ehdr,sizeof(Elf32_Ehdr)) != sizeof(Elf32_Ehdr)){
    perror("Incomplete faulty ehdr");
    exit(1);
  }

  //Case- the no. of program headers are 0
  //the executable must contain atleast one program header
  if(ehdr->e_phnum== 0){
    perror("No entries in Program Header");
    exit(1);
  }


  //Allocate memory for phdr dynamically
  phdr= (Elf32_Phdr*)malloc(sizeof(Elf32_Phdr));
  
  //Case- memory could not be allocated for phdr
  if(phdr== NULL){
    perror("Dynamic memory allocation for program header failed");
    exit(1);
  }

  //Function pointer for the program entry point
  // initially no entry point has been found, so points to NULL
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
    int entry_in_segment=
        phdr->p_type == PT_LOAD 
        && phdr->p_vaddr <= ehdr->e_entry
        && phdr->p_vaddr + phdr->p_memsz >= ehdr->e_entry;
    if(entry_in_segment){

          //3. Allocate memory of the size "p_memsz" using mmap function
          virtual_mem=mmap(
              NULL,
              phdr->p_memsz, 
              PROT_READ|PROT_WRITE|PROT_EXEC,
              MAP_ANONYMOUS|MAP_PRIVATE, 
              0, 
              0
          );
          
          //Check whether mmap failed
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

          //4.Branch to the entry point address of the newly loaded segment
          int8_t* entrypoint = 
                (uint8_t*) virtual_mem
                + ehdr->e_entry
                - phdr->p_vaddr; 

          //5.Convert the entry address into a function pointer corresponding to fib.c's "_start" function
			    _start = (int(*)(void))entrypoint;  
        	break;
      }
  }

 //make sure an entry point was found
  if(_start == NULL){
		perror("Entry point segment could not be found");
		exit(1);
	}

  //execute _start() and display its return value
  int result = _start();
  printf("User _start return value = %d\n",result);
  
  //Release the memory used for the loaded segment
  munmap(virtual_mem, phdr->p_memsz);
}
