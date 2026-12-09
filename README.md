# Malloc


## New concepts
Page: is the fixed-size block the OS use to manage memory - usually 4096 on Linux.
        The Kernel dosen't track memory byte by byte; it tracks it page by page

## Tools
### Functions
```
void *mmap(size_t length; void addr[length], size_t length, int prot, int flags, int fd, off_t offset);
```
This function asks the OS for a chunck of memory.
It maps a region of vitual memory into the process. You get a pointer to that region and use it like a normal buffer (ptr[i] = ...).

```
int munmap(size_t length;void addr[length], size_t length);
```
This function tell to the kenel "I m done with this mapped region - unmap it.

```
long page_size = sysconf(_SC_PAGESIZE);
```
returns the size of one memory page in bytes (usually 4096 on Linux).
A page is the smallest chunck of memory the OS manage.

```
int getrlimit(int resource, struct rlimit *rlim);
```
This function is used in this project to know how much memory we are allowed to allocate.
resource : soft linit - what you can use
rlim : hard limit

### Others
lift/libc functions: functions useful for calloc, realloc.
libpthread: for a thread-safe allocation.