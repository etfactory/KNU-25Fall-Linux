#include <stdio.h>
#include <unistd.h>
#include <signal.h>
#include <unistd.h>

void alarmSignal(){
	printf("Wake up.\n");
	exit(0);
}

int main() {
	singal(SIGALRM, alarmSignal);
	alarm(5);
	printf("loop..\n");
	while(1){
		sleep(1);
		printf("1 sec...\n");
	}
	printf("Wake up.\n");
}
