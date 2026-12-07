#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HASH_SIZE 101
#define NAME_SIZE 50

typedef enum
{
    READY,
    RUNNING,
    WAITING,
    TERMINATED
} ProcessState;

typedef struct PCB
{
    int pid;
    char name[NAME_SIZE];

    int burstTime;
    int remainingTime;

    int executedTime;
    int completionTime;
    int waitingTime;

    int ioStart;
    int ioDuration;
    int ioRemaining;

    int ioDone;
    int inputOrder;

    ProcessState state;

    struct PCB *next;
} PCB;

typedef struct Queue
{
    PCB *head;
    PCB *tail;
    int size;
} Queue;

typedef struct HashNode
{
    int pid;
    PCB *process;
    struct HashNode *next;
} HashNode;

typedef struct HashMap
{
    HashNode **table;
    int capacity;
    int size;
} HashMap;

typedef struct KillEvent
{
    int pid;
    int killTime;
    struct KillEvent *next;
} KillEvent;

typedef struct Scheduler
{
    HashMap *processMap;

    Queue *readyQueue;
    Queue *waitingQueue;
    Queue *terminatedQueue;

    PCB *runningProcess;

    KillEvent *killHead;

    int nextOrder;
    int currentTime;
} Scheduler;

void initializeQueue(Queue *q)
{
    q->head = NULL;
    q->tail = NULL;
    q->size = 0;
}

int enqueue(Queue *q, PCB *p)
{
    if (q == NULL || p == NULL)
        return 0;

    p->next = NULL;

    if (q->head == NULL)
    {
        q->head = p;
        q->tail = p;
    }
    else
    {
        q->tail->next = p;
        q->tail = p;
    }

    q->size++;
    return 1;
}

PCB *dequeue(Queue *q)
{
    if (q == NULL || q->head == NULL)
        return NULL;

    PCB *p = q->head;

    q->head = q->head->next;

    if (q->head == NULL)
        q->tail = NULL;

    p->next = NULL;
    q->size--;

    return p;
}

int removeProcess(Queue *q, PCB *p)
{
    if (q == NULL || p == NULL || q->head == NULL)
        return 0;

    PCB *curr = q->head;
    PCB *prev = NULL;

    while (curr != NULL && curr != p)
    {
        prev = curr;
        curr = curr->next;
    }

    if (curr == NULL)
        return 0;

    if (prev == NULL)
    {
        q->head = curr->next;
    }
    else
    {
        prev->next = curr->next;
    }

    if (curr == q->tail)
        q->tail = prev;

    curr->next = NULL;
    q->size--;

    return 1;
}

int hashFunction(int pid, int capacity)
{
    return pid % capacity;
}

HashMap *initializeHashMap(int capacity)
{
    if (capacity <= 0)
        return NULL;

    HashMap *h = malloc(sizeof(HashMap));

    if (h == NULL)
        return NULL;

    h->table = calloc(capacity, sizeof(HashNode *));

    if (h->table == NULL)
    {
        free(h);
        return NULL;
    }

    h->capacity = capacity;
    h->size = 0;

    return h;
}

PCB *searchHashMap(HashMap *h, int pid)
{
    if (h == NULL || pid <= 0)
        return NULL;

    int idx = hashFunction(pid, h->capacity);

    HashNode *curr = h->table[idx];

    while (curr != NULL)
    {
        if (curr->pid == pid)
            return curr->process;

        curr = curr->next;
    }

    return NULL;
}

int insertHashMap(HashMap *h, PCB *p)
{
    if (h == NULL || p == NULL)
        return 0;

    int idx = hashFunction(p->pid, h->capacity);

    HashNode *curr = h->table[idx];

    while (curr != NULL)
    {
        if (curr->pid == p->pid)
            return 0;

        curr = curr->next;
    }

    HashNode *newNode = malloc(sizeof(HashNode));

    if (newNode == NULL)
        return 0;

    newNode->pid = p->pid;
    newNode->process = p;

    newNode->next = h->table[idx];
    h->table[idx] = newNode;

    h->size++;

    return 1;
}

void destroyHashMap(HashMap *h)
{
    if (h == NULL)
        return;

    for (int i = 0; i < h->capacity; i++)
    {
        HashNode *curr = h->table[i];

        while (curr != NULL)
        {
            HashNode *temp = curr;
            curr = curr->next;

            free(temp);
        }
    }

    free(h->table);
    free(h);
}

PCB *createProcess(int pid, char *name,
                   int burstTime, int ioStart, int ioDuration)
{

    if (pid <= 0 || name == NULL ||
        burstTime <= 0 || ioStart < 0 ||
        ioDuration < 0 ||
        (ioDuration > 0 &&
         (ioStart <= 0 || ioStart >= burstTime)) ||
        strlen(name) >= NAME_SIZE)
    {

        return NULL;
    }

    PCB *p = malloc(sizeof(PCB));

    if (p == NULL)
        return NULL;

    p->pid = pid;
    strcpy(p->name, name);

    p->burstTime = burstTime;
    p->remainingTime = burstTime;

    p->ioStart = ioStart;
    p->ioDuration = ioDuration;
    p->ioRemaining = ioDuration;

    p->executedTime = 0;
    p->completionTime = -1;
    p->waitingTime = 0;

    p->ioDone = 0;
    p->inputOrder = 0;

    p->state = READY;
    p->next = NULL;

    return p;
}

Scheduler *initializeScheduler(int capacity)
{
    Scheduler *s = malloc(sizeof(Scheduler));

    if (s == NULL)
        return NULL;

    s->processMap = NULL;
    s->readyQueue = NULL;
    s->waitingQueue = NULL;
    s->terminatedQueue = NULL;

    s->runningProcess = NULL;
    s->killHead = NULL;

    s->currentTime = 0;
    s->nextOrder = 0;

    s->processMap = initializeHashMap(capacity);

    s->readyQueue = malloc(sizeof(Queue));
    s->waitingQueue = malloc(sizeof(Queue));
    s->terminatedQueue = malloc(sizeof(Queue));

    if (s->processMap == NULL ||
        s->readyQueue == NULL ||
        s->waitingQueue == NULL ||
        s->terminatedQueue == NULL)
    {

        if (s->processMap != NULL)
            destroyHashMap(s->processMap);

        free(s->readyQueue);
        free(s->waitingQueue);
        free(s->terminatedQueue);
        free(s);

        return NULL;
    }

    initializeQueue(s->readyQueue);
    initializeQueue(s->waitingQueue);
    initializeQueue(s->terminatedQueue);

    return s;
}

int addProcess(Scheduler *s, int pid, char *name,
               int burstTime, int ioStart, int ioDuration)
{

    if (s == NULL)
        return 0;

    PCB *p = createProcess(pid, name,
                           burstTime, ioStart, ioDuration);

    if (p == NULL)
        return 0;

    if (!insertHashMap(s->processMap, p))
    {
        free(p);
        return 0;
    }

    if (!enqueue(s->readyQueue, p))
    {
        free(p);
        return 0;
    }

    p->inputOrder = s->nextOrder++;

    return 1;
}

PCB *getProcess(Scheduler *s, int pid)
{
    if (s == NULL)
        return NULL;

    return searchHashMap(s->processMap, pid);
}

int addKillEvent(Scheduler *s, int pid, int killTime)
{
    if (s == NULL || pid <= 0 || killTime < 0)
        return 0;

    KillEvent *newEvent = malloc(sizeof(KillEvent));

    if (newEvent == NULL)
        return 0;

    newEvent->pid = pid;
    newEvent->killTime = killTime;
    newEvent->next = NULL;

    KillEvent *curr = s->killHead;
    KillEvent *prev = NULL;

    while (curr != NULL && curr->killTime <= killTime)
    {
        prev = curr;
        curr = curr->next;
    }

    if (prev == NULL)
    {
        newEvent->next = s->killHead;
        s->killHead = newEvent;
    }
    else
    {
        newEvent->next = curr;
        prev->next = newEvent;
    }

    return 1;
}

void removeKillEvents(Scheduler *s, int pid)
{
    KillEvent *curr = s->killHead;
    KillEvent *prev = NULL;

    while (curr != NULL)
    {
        if (curr->pid == pid)
        {
            KillEvent *temp = curr;

            if (prev == NULL)
                s->killHead = curr->next;
            else
                prev->next = curr->next;

            curr = curr->next;
            free(temp);
        }
        else
        {
            prev = curr;
            curr = curr->next;
        }
    }
}

void moveToTerminated(Scheduler *s, PCB *p, int completionTime)
{
    if (s == NULL || p == NULL)
        return;

    p->state = TERMINATED;
    p->completionTime = completionTime;

    enqueue(s->terminatedQueue, p);
}

void handleKillEvents(Scheduler *s)
{
    while (s->killHead != NULL &&
           s->killHead->killTime <= s->currentTime)
    {

        KillEvent *event = s->killHead;

        int pid = event->pid;

        s->killHead = event->next;
        free(event);

        PCB *p = getProcess(s, pid);

        if (p == NULL || p->state == TERMINATED)
            continue;

        if (p->state == READY)
        {
            removeProcess(s->readyQueue, p);
        }
        else if (p->state == WAITING)
        {
            removeProcess(s->waitingQueue, p);
        }
        else if (p->state == RUNNING)
        {
            s->runningProcess = NULL;
        }

        moveToTerminated(s, p, s->currentTime);

        removeKillEvents(s, pid);
    }
}

void handleIO(Scheduler *s)
{
    PCB *curr = s->waitingQueue->head;

    while (curr != NULL)
    {
        PCB *next = curr->next;

        curr->ioRemaining--;

        if (curr->ioRemaining == 0)
        {
            removeProcess(s->waitingQueue, curr);

            curr->state = READY;
            enqueue(s->readyQueue, curr);
        }

        curr = next;
    }
}

void scheduleProcess(Scheduler *s)
{
    if (s->runningProcess != NULL)
        return;

    PCB *p = dequeue(s->readyQueue);

    if (p != NULL)
    {
        p->state = RUNNING;
        s->runningProcess = p;
    }
}

void executeTick(Scheduler *s)
{
    handleKillEvents(s);

    scheduleProcess(s);

    PCB *curr = s->readyQueue->head;

    while (curr != NULL)
    {
        curr->waitingTime++;
        curr = curr->next;
    }

    if (s->runningProcess != NULL)
    {
        PCB *p = s->runningProcess;

        p->remainingTime--;
        p->executedTime++;
    }

    handleIO(s);

    if (s->runningProcess != NULL)
    {
        PCB *p = s->runningProcess;

        if (p->remainingTime == 0)
        {
            s->runningProcess = NULL;

            moveToTerminated(s, p, s->currentTime + 1);
        }
        else if (p->ioDuration > 0 &&
                 !p->ioDone &&
                 p->executedTime == p->ioStart)
        {

            s->runningProcess = NULL;

            p->ioDone = 1;
            p->state = WAITING;

            enqueue(s->waitingQueue, p);
        }
    }

    s->currentTime++;
}

void runScheduler(Scheduler *s)
{
    if (s == NULL)
        return;

    while (s->terminatedQueue->size < s->processMap->size)
    {
        executeTick(s);
    }
}

void displayResults(Scheduler *s)
{
    if (s == NULL)
        return;

    printf("\n================ SCHEDULING RESULTS ================\n\n");

    printf("%-8s %-12s %-10s %-10s %-10s %-12s %-10s\n",
           "PID", "Name", "CPU Burst", "CPU Used",
           "IO Used", "Turnaround", "Waiting");

    for (int order = 0; order < s->nextOrder; order++)
    {

        PCB *p = NULL;

        for (int i = 0; i < s->processMap->capacity; i++)
        {
            HashNode *node = s->processMap->table[i];

            while (node != NULL)
            {
                if (node->process->inputOrder == order)
                {
                    p = node->process;
                    break;
                }

                node = node->next;
            }

            if (p != NULL)
                break;
        }

        if (p == NULL || p->state != TERMINATED)
            continue;

        int actualIO = 0;

        if (p->ioDone)
        {
            actualIO = p->ioDuration - p->ioRemaining;
        }

        int turnaround = p->completionTime;

        int waiting = turnaround -
                      p->executedTime -
                      actualIO;

        printf("%-8d %-12s %-10d %-10d %-10d %-12d %-10d\n",
               p->pid,
               p->name,
               p->burstTime,
               p->executedTime,
               actualIO,
               turnaround,
               waiting);
    }

    printf("\n=====================================================\n");
}

void destroyScheduler(Scheduler *s)
{
    if (s == NULL)
        return;

    if (s->processMap != NULL)
    {
        for (int i = 0; i < s->processMap->capacity; i++)
        {
            HashNode *curr = s->processMap->table[i];

            while (curr != NULL)
            {
                free(curr->process);
                curr = curr->next;
            }
        }

        destroyHashMap(s->processMap);
    }

    KillEvent *curr = s->killHead;

    while (curr != NULL)
    {
        KillEvent *temp = curr;
        curr = curr->next;
        free(temp);
    }

    free(s->readyQueue);
    free(s->waitingQueue);
    free(s->terminatedQueue);

    free(s);
}

int main()
{
    int n, k;

    printf("Enter number of processes: ");

    if (scanf("%d", &n) != 1 || n <= 0)
    {
        printf("Invalid number of processes.\n");
        return 1;
    }

    Scheduler *s = initializeScheduler(n * 2 + 1);

    if (s == NULL)
    {
        printf("Scheduler initialization failed.\n");
        return 1;
    }

    printf("\nEnter process details:\n");
    printf("Format: Name PID CPU_Burst IO_Start IO_Duration\n\n");

    int validInput = 1;

    for (int i = 0; i < n; i++)
    {
        char name[NAME_SIZE];
        int pid, burstTime, ioStart, ioDuration;

        if (scanf("%49s %d %d %d %d",
                  name, &pid, &burstTime,
                  &ioStart, &ioDuration) != 5)
        {

            validInput = 0;
            break;
        }

        if (!addProcess(s, pid, name,
                        burstTime, ioStart, ioDuration))
        {

            printf("Invalid process details or duplicate PID.\n");
            validInput = 0;
            break;
        }
    }

    if (validInput)
    {
        printf("\nEnter number of KILL events: ");

        if (scanf("%d", &k) != 1 || k < 0)
            validInput = 0;
    }

    if (validInput)
    {
        printf("\nEnter KILL events:\n");
        printf("Format: KILL PID Time\n\n");

        for (int i = 0; i < k; i++)
        {
            char command[10];
            int pid, killTime;

            if (scanf("%9s %d %d",
                      command, &pid, &killTime) != 3)
            {

                validInput = 0;
                break;
            }

            if (strcmp(command, "KILL") != 0 ||
                getProcess(s, pid) == NULL ||
                !addKillEvent(s, pid, killTime))
            {

                printf("Invalid KILL event.\n");
                validInput = 0;
                break;
            }
        }
    }

    if (validInput)
    {
        printf("\nStarting FCFS Scheduler...\n");

        runScheduler(s);

        displayResults(s);
    }
    else
    {
        printf("\nInvalid input. Scheduler execution cancelled.\n");
    }

    destroyScheduler(s);

    return validInput ? 0 : 1;
}
