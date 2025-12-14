#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>

#define N_CHILDREN 10
#define TIME_QUANTUM_DEFAULT 3

// Process Status
typedef enum {
	READY,
	RUNNING,
	SLEEP,
	DONE
} State;

// PCB Structure
typedef struct {
	pid_t pid;
	int remaining_q;
	State state;
	int io_wait_time;
	time_t start_time;
	time_t end_time;
	int total_wait_time;
} PCB;

PCB pcb_table[N_CHILDREN];
int current_process_idx = -1;

void print_report(){
	printf("RESULT:\n");

	double total_time = 0;
	double total_waiting = 0;
	
	for(int i=0; i<N_CHILDREN; i++){
		double turn = difftime(pcb_table[i].end_time, pcb_table[i].start_time);
		total_time += turn;
		total_waiting += pcb_table[i].total_wait_time;

		printf("TOTAL:\t %d\t%.1f SEC.\n", pcb_table[i].pid, turn);
	}
	printf("AVG:\t %.2f SEC.\n", total_time/N_CHILDREN);
	printf("WAITING AVG:\t %.2f SEC.\n", total_waiting/N_CHILDREN);
}
// Parent Process
void parent_process() {
	printf("Starting Scheduler...\n");

	alarm(1);

	while(1){
		pause();
	}
}

// Child Process
void child_process(int id) {
	srand(time(NULL)^(getpid()<<16));

	int cpu_burst=(rand()%10)+1;
	printf("[%d] Created. CPU Burst: %d\n", getpid(), cpu_burst);
	
	while(1){
		sleep(1);
		cpu_burst--;

		if(cpu_burst<=0){
			int action = rand()%10;
			if(action!=0)
				exit(0);
			else {
				kill(getppid(), SIGUSR1);
				cpu_burst = (rand()%10)+1;
				pause();
			}
		}
	}
}

void scheduling() {
	int prev_idx = current_process_idx;
	int next_idx = -1;
	int i;

	if(prev_idx != -1 && pcb_table[prev_idx].state == RUNNING) {
        	kill(pcb_table[prev_idx].pid, SIGSTOP);
        	pcb_table[prev_idx].state = READY;
    	}

	for(i = 1; i <= N_CHILDREN; i++) {
        	int idx = (prev_idx + i) % N_CHILDREN;
        	if (pcb_table[idx].state == READY && pcb_table[idx].remaining_q > 0) {
            		next_idx = idx;
            		break;
        	}
    	}

	if(next_idx==-1){
		int active_count = 0;
		int all_exhausted = 1;

		for(int k=0; k<N_CHILDREN; k++) {
			if(pcb_table[k].state != DONE) {
				active_count++;
				if(pcb_table[k].remaining_q > 0) {
					all_exhausted = 0;
				}
			}
		}

		if (active_count == 0) {
			printf("All Processes Finished\n");

			print_report();

			exit(0);
		}

		if (all_exhausted) {
			printf("All Quantums Exhausted.\n");
			for (int k=0; k<N_CHILDREN; k++) {
				if (pcb_table[k].state != DONE)
					pcb_table[k].remaining_q = TIME_QUANTUM_DEFAULT;
			}
			scheduling();
			return;
		}

		current_process_idx = -1;
		printf("CPU IDLE\n");
		return;
	}

	current_process_idx = next_idx;
	pcb_table[next_idx].state = RUNNING;

	printf("Switch to Child %d, Remaining Q %d\n", pcb_table[next_idx].pid, pcb_table[next_idx].remaining_q);

	kill(pcb_table[next_idx].pid, SIGCONT);
}

void handle_alarm(int sig){
	for (int i=0; i<N_CHILDREN; i++) {
		if (pcb_table[i].state == SLEEP) {
			pcb_table[i].io_wait_time--;
			if (pcb_table[i].io_wait_time <= 0) {
				pcb_table[i].state = READY;
				printf("I/O DONE.\n");
			}
		} else if (pcb_table[i].state == READY)
			pcb_table[i].total_wait_time++;
	}

	if (current_process_idx != -1){
		pcb_table[current_process_idx].remaining_q--;

		if(pcb_table[current_process_idx].remaining_q<=0)
			scheduling();
	} else {
		scheduling();
	}

	alarm(1);
}

void handle_io_req(int sig) {
	if (current_process_idx != -1) {
		int idx = current_process_idx;

		pcb_table[idx].state=SLEEP;
		pcb_table[idx].io_wait_time = (rand()%5)+1;

		printf("IO REQ: CHILD %d BLOCKED FOR %d SEC.\n", pcb_table[idx].pid, pcb_table[idx].io_wait_time);

		kill(pcb_table[idx].pid, SIGSTOP);

		current_process_idx = -1;
		scheduling();
	}
}

void handle_child_exit(int sig) {
	int status;
	pid_t pid;

	while((pid = waitpid(-1, &status, WNOHANG))>0){
		for(int i=0; i<N_CHILDREN; i++){
			if(pcb_table[i].pid == pid) {
				pcb_table[i].state = DONE;

				pcb_table[i].end_time = time(NULL);

				printf("CHILD %d TERMINATED.\n", pid);

				if (current_process_idx == i){
					current_process_idx = -1;
					scheduling();
				}
				break;
			}
		}
	}
}

void setup_signals() {
	struct sigaction sa;
    
	// SIGALRM (Timer)
	sa.sa_handler = handle_alarm;
	sigfillset(&sa.sa_mask);
	sa.sa_flags = SA_RESTART; 
	sigaction(SIGALRM, &sa, NULL);

    	// SIGUSR1 (I/O Request)
    	sa.sa_handler = handle_io_req;
    	sigfillset(&sa.sa_mask);
    	sa.sa_flags = SA_RESTART;
    	sigaction(SIGUSR1, &sa, NULL);

    	// SIGCHLD (Child Exit)
    	sa.sa_handler = handle_child_exit;
    	sigfillset(&sa.sa_mask);
    	sa.sa_flags = SA_RESTART;
    	sigaction(SIGCHLD, &sa, NULL);
}

int main() {
	srand(time(NULL));
	setup_signals();

	for (int i=0; i<N_CHILDREN; i++) {
		pid_t pid = fork();

		if (pid<0){
			perror("FAILED\n");
			exit(1);
		} else if (pid == 0) {
			child_process(i);
			exit(0);
		} else {
			pcb_table[i].pid = pid;
			pcb_table[i].remaining_q = TIME_QUANTUM_DEFAULT;
			pcb_table[i].state = READY;
			pcb_table[i].io_wait_time = 0;

			pcb_table[i].total_wait_time = 0;

			pcb_table[i].start_time = time(NULL);

			kill(pid, SIGSTOP);
		}
	}

	parent_process();

	return 0;
}
