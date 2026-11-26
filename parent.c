#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include "shared.h"


int main(void){
    srand(time(NULL));
//=====Объявил переменные==========
    char *word = NULL;
    char *name1 = NULL;
    char *name2 = NULL;
    int res = 0;
    int file1 = -1;
    int file2 = -1;
    int map1 = -1;
    int map2 = -1;
    Shared *sh1 = NULL;
    Shared *sh2 = NULL;
    int pid1 = -1;
    int pid2 = -1;

//=====Блокирую сигналы, которые буду ждать через sigwait==========
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGUSR1);
    sigaddset(&set, SIGUSR2);
    sigaddset(&set, SIGCHLD);
    if (sigprocmask(SIG_BLOCK, &set, NULL) == -1){
        perror("sigprocmask");
        return 1;
    }
    sigset_t wait_set;
    sigemptyset(&wait_set);
    sigaddset(&wait_set, SIGUSR2);
    sigaddset(&wait_set, SIGCHLD);

//=======Считываю ввод имен файлов========

    printf("(parent pid=%d) Введите название первого файла: ", getpid());
    fflush(stdout);
    size_t cap1 = 0;
    ssize_t len1 = getline(&name1, &cap1, stdin);
    if (len1 == -1){
        fprintf(stderr, "(parent pid=%d) Не удалось считать название файла\n", getpid());
        res = 1;
        goto end;
    }
    if (name1[len1-1] == '\n'){
        name1[len1-1] = '\0';
        len1--;
    }
    if (len1 <= 0){
        fprintf(stderr, "(parent pid=%d) Нельзя вводить пустое название файла\n", getpid());
        res = 1;
        goto end;
    }

    printf("(parent pid=%d) Введите название второго файла: ", getpid());
    fflush(stdout);
    size_t cap2 = 0;
    ssize_t len2 = getline(&name2, &cap2, stdin);
    if (len2 == -1){
        fprintf(stderr, "(parent pid=%d) Не удалось считать название файла\n", getpid());
        res = 1;
        goto end;
    }
    if (name2[len2-1] == '\n'){
        name2[len2-1] = '\0';
        len2--;
    }
    if (len2 <= 0){
        fprintf(stderr, "(parent pid=%d) Нельзя вводить пустое название файла\n", getpid());
        res = 1;
        goto end;
    }

//=======Создаю отображаемые файлы (по одному на ребёнка)========

    map1 = open("child1.map", O_RDWR | O_CREAT | O_TRUNC, 0600);
    if (map1 == -1){
        perror("open");
        res = 1;
        goto end;
    }
    if (ftruncate(map1, sizeof(Shared)) == -1){
        perror("ftruncate");
        res = 1;
        goto end;
    }
    sh1 = mmap(NULL, sizeof(Shared), PROT_READ | PROT_WRITE, MAP_SHARED, map1, 0);
    if (sh1 == MAP_FAILED){
        perror("mmap");
        sh1 = NULL;
        res = 1;
        goto end;
    }

    map2 = open("child2.map", O_RDWR | O_CREAT | O_TRUNC, 0600);
    if (map2 == -1){
        perror("open");
        res = 1;
        goto end;
    }
    if (ftruncate(map2, sizeof(Shared)) == -1){
        perror("ftruncate");
        res = 1;
        goto end;
    }
    sh2 = mmap(NULL, sizeof(Shared), PROT_READ | PROT_WRITE, MAP_SHARED, map2, 0);
    if (sh2 == MAP_FAILED){
        perror("mmap");
        sh2 = NULL;
        res = 1;
        goto end;
    }

//======открываю первый файл и запускаю потомка первого=======

    file1 = open(name1, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (file1 == -1) {
        perror("open");
        res = 1;
        goto end;
    }

    fflush(stdout);
    pid1 = fork();
    if(pid1 == -1){
        perror("fork");
        res = 1;
        goto end;
    }
    if (pid1 == 0) {
        if (dup2(file1, 1) == -1){
            perror("dup2");
            exit(1);
        }
        close(file1);
        close(map1);
        close(map2);
        execl("./child", "child1", "child1.map", NULL);
        perror("execl");
        exit(1);
    }
    printf("(parent pid=%d) создал процесс child1 (pid=%d)\n", getpid(), pid1);
    close(file1);
    file1 = -1;

//======открываю второй файл и запускаю потомка второго=======

    file2 = open(name2, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (file2 == -1) {
        perror("open");
        res = 1;
        goto end;
    }

    fflush(stdout);
    pid2 = fork();
    if(pid2 == -1){
        perror("fork");
        res = 1;
        goto end;
    }
    if (pid2 == 0) {
        if (dup2(file2, 1) == -1){
            perror("dup2");
            exit(1);
        }
        close(file2);
        close(map1);
        close(map2);
        execl("./child", "child2", "child2.map", NULL);
        perror("execl");
        exit(1);
    }
    printf("(parent pid=%d) создал процесс child2 (pid=%d)\n", getpid(), pid2);
    close(file2);
    file2 = -1;

//======читаю строки и отправляю детям через отображаемые файлы=======

    size_t cap = 0;
    ssize_t len;
    printf("(parent pid=%d) Введите слово: ", getpid());
    fflush(stdout);
    while ((len = getline(&word, &cap, stdin)) != -1){
        Shared *sh;
        int pid;
        if (rand()%100 < 80){
            sh = sh1;
            pid = pid1;
            printf("(parent pid=%d) отправил слово в процесс child1\n", getpid());
        }else {
            sh = sh2;
            pid = pid2;
            printf("(parent pid=%d) отправил слово в процесс child2\n", getpid());
        }
        fflush(stdout);

        for (ssize_t off = 0; off < len; off += BUF_SIZE){
            int n = BUF_SIZE;
            if (len - off < BUF_SIZE)
                n = len - off;
            memcpy(sh->data, word + off, n);
            sh->len = n;
            if (kill(pid, SIGUSR1) == -1){
                perror("kill");
                res = 1;
                goto end;
            }
            int sig;
            if (sigwait(&wait_set, &sig) != 0){
                fprintf(stderr, "(parent pid=%d) ошибка sigwait\n", getpid());
                res = 1;
                goto end;
            }
            if (sig == SIGCHLD){
                fprintf(stderr, "(parent pid=%d) дочерний процесс неожиданно завершился\n", getpid());
                res = 1;
                goto end;
            }
        }
        printf("(parent pid=%d) Введите слово: ", getpid());
        fflush(stdout);
    }

end:
    if (pid1 > 0 && sh1 != NULL){
        sh1->done = 1;
        kill(pid1, SIGUSR1);
    }
    if (pid2 > 0 && sh2 != NULL){
        sh2->done = 1;
        kill(pid2, SIGUSR1);
    }
    if (pid1 > 0) waitpid(pid1, NULL, 0);
    if (pid2 > 0) waitpid(pid2, NULL, 0);

    if (sh1 != NULL) munmap(sh1, sizeof(Shared));
    if (sh2 != NULL) munmap(sh2, sizeof(Shared));
    close(map1);
    close(map2);
    unlink("child1.map");
    unlink("child2.map");
    close(file1);
    close(file2);
    free(word);
    free(name1);
    free(name2);
    return res;

}
