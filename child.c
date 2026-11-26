#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/mman.h>
#include "shared.h"

int main(int argc, char *argv[]){
    if (argc != 2){
        fprintf(stderr, "Использование: %s <отображаемый файл>\n", argv[0]);
        return 1;
    }

    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGUSR1);
    if (sigprocmask(SIG_BLOCK, &set, NULL) == -1){
        perror("sigprocmask");
        return 1;
    }

    int fd = open(argv[1], O_RDWR);
    if (fd == -1){
        perror("open");
        return 1;
    }
    Shared *sh = mmap(NULL, sizeof(Shared), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (sh == MAP_FAILED){
        perror("mmap");
        close(fd);
        return 1;
    }
    close(fd);

    char out[BUF_SIZE];
    int res = 0;
    while (1){
        int sig;
        if (sigwait(&set, &sig) != 0){
            fprintf(stderr, "(%s pid=%d) ошибка sigwait\n", argv[0], getpid());
            res = 1;
            break;
        }
        if (sh->done)
            break;

        int j = 0;
        for (int i = 0; i < sh->len; i++){
            if (strchr("aeiouyAEIOUY", sh->data[i]) == NULL){
                out[j] = sh->data[i];
                j++;
            }
        }
        if (write(1, out, j) == -1){
            perror("write");
            res = 1;
            break;
        }
        fprintf(stderr, "(%s pid=%d) записал в файл: %.*s", argv[0], getpid(), j, out);

        if (kill(getppid(), SIGUSR2) == -1){
            perror("kill");
            res = 1;
            break;
        }
    }

    munmap(sh, sizeof(Shared));
    return res;
}
