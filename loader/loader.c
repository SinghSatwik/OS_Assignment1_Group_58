#include "loader.h"

Elf32_Ehdr *ehdr;
Elf32_Phdr *phdr;
int fd;

void *virtual_mem;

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
void load_and_run_elf(char *exe) {

  fd = open(exe, O_RDONLY);
  
  //check whether the ELF file was opened successfully
  if(fd<0){
    perror("File cannot be opened");
    exit(1);
  }

  //start reading from the beginning of the file
  lseek(fd,0,SEEK_SET);

  //allocate memory for the ELF header
  ehdr = (Elf32_Ehdr*)malloc(sizeof(Elf32_Ehdr));

  //check whether memory allocation failed
  if(ehdr==NULL){
    perror("Dynamic Memory allocation for ELF header failed");
    exit(1);
  }

  //check that the complete ELF header was read
  if(read(fd,ehdr,sizeof(Elf32_Ehdr)) != sizeof(Elf32_Ehdr)){
    perror("Incomplete faulty ehdr");
    exit(1);
  }

  //at least one program header is required
  if(ehdr->e_phnum== 0){
    perror("No entries in Program Header");
    exit(1);
  }


  //allocate memory for one program header
  phdr= (Elf32_Phdr*)malloc(sizeof(Elf32_Phdr));
  
  //Check whether memory allocation failed
  if(phdr== NULL){
    perror("Dynamic memory allocation for program header failed");
    exit(1);
  }

  //Function pointer for the program entry point
  int(*_start)(void)= NULL;
  
  //2. Iterate through the PHDR table
  for(int i = 0; i < ehdr->e_phnum; i++){

    //find the PT_LOAD segment containing the entry point
    off_t phdr_offset = ehdr->e_phoff+i*(sizeof(Elf32_Phdr));
    lseek(fd,phdr_offset,SEEK_SET);
    
    //read the current program header
    if(read(fd,phdr,sizeof(Elf32_Phdr))!= sizeof(Elf32_Phdr)){
      perror("Could not read program header");
      exit(1);
    }

    //check whether this PT_LOAD segment contains the entry point
    int entry_in_segment=
        (phdr->p_type == PT_LOAD) &&
        (phdr->p_vaddr <= ehdr->e_entry) &&
        (phdr->p_vaddr + phdr->p_memsz >= ehdr->e_entry);
    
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
            perror("Memory mapping failed");
            exit(1);
          }

          //move to the segment's location in the ELF file
          lseek(fd,phdr->p_offset,SEEK_SET);
          
          //copy the segment into the allocated memory
          if(read(fd,virtual_mem,phdr->p_memsz) != phdr->p_memsz){
            perror("Segment data could not be copied");
            exit(1);
          }

          //calculate the entry point address within the loaded segment
          uint8_t* entrypoint = 
                (uint8_t*) virtual_mem
                + ehdr->e_entry
                - phdr->p_vaddr; 

          //5.Convert the entry address into a function pointer corresponding to fib.c's "_start" function
			    _start = (int(*)(void))entrypoint;  

          //when the required segment has been found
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
  
  //release the memory used for the loaded segment
  munmap(virtual_mem, phdr->p_memsz);
}
