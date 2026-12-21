#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

#define MAX_THREADS 10

typedef struct
{
    int *arr;
    int front;
    int rear;
    int count;
    int capacity;
    int aborted;

    pthread_mutex_t lock;
    pthread_cond_t spaceAvailable;
    pthread_cond_t itemAvailable;
} CircularBuffer;

typedef struct
{
    int *values;
    int start;
    int end;
} ProducerInfo;

typedef struct
{
    int items;
} ConsumerInfo;

CircularBuffer buffer;

int totalConsumed = 0;
long long totalSum = 0;

int initializeBuffer(int capacity)
{
    buffer.arr = malloc(capacity * sizeof(int));

    if (buffer.arr == NULL)
    {
        return 0;
    }

    buffer.front = 0;
    buffer.rear = 0;
    buffer.count = 0;
    buffer.capacity = capacity;
    buffer.aborted = 0;

    if (pthread_mutex_init(&buffer.lock, NULL) != 0)
    {
        free(buffer.arr);
        return 0;
    }

    if (pthread_cond_init(&buffer.spaceAvailable, NULL) != 0)
    {
        pthread_mutex_destroy(&buffer.lock);
        free(buffer.arr);
        return 0;
    }

    if (pthread_cond_init(&buffer.itemAvailable, NULL) != 0)
    {
        pthread_cond_destroy(&buffer.spaceAvailable);
        pthread_mutex_destroy(&buffer.lock);
        free(buffer.arr);
        return 0;
    }

    return 1;
}

int insert(int value)
{
    pthread_mutex_lock(&buffer.lock);

    while (buffer.count == buffer.capacity && !buffer.aborted)
    {
        pthread_cond_wait(&buffer.spaceAvailable, &buffer.lock);
    }

    if (buffer.aborted)
    {
        pthread_mutex_unlock(&buffer.lock);
        return 0;
    }

    buffer.arr[buffer.rear] = value;

    buffer.rear = (buffer.rear + 1) % buffer.capacity;
    buffer.count++;

    pthread_cond_signal(&buffer.itemAvailable);

    pthread_mutex_unlock(&buffer.lock);

    return 1;
}

int removeItem(int *value)
{
    pthread_mutex_lock(&buffer.lock);

    while (buffer.count == 0 && !buffer.aborted)
    {
        pthread_cond_wait(&buffer.itemAvailable, &buffer.lock);
    }

    if (buffer.aborted)
    {
        pthread_mutex_unlock(&buffer.lock);
        return 0;
    }

    *value = buffer.arr[buffer.front];

    buffer.front = (buffer.front + 1) % buffer.capacity;
    buffer.count--;

    pthread_cond_signal(&buffer.spaceAvailable);

    pthread_mutex_unlock(&buffer.lock);

    return 1;
}

void *produce(void *arg)
{
    ProducerInfo *info = (ProducerInfo *)arg;

    for (int i = info->start; i < info->end; i++)
    {
        if (!insert(info->values[i]))
        {
            break;
        }
    }

    return NULL;
}

void *consume(void *arg)
{
    ConsumerInfo *info = (ConsumerInfo *)arg;

    int value;
    int count = 0;
    long long sum = 0;

    for (int i = 0; i < info->items; i++)
    {
        if (!removeItem(&value))
        {
            break;
        }

        count++;
        sum += value;
    }

    pthread_mutex_lock(&buffer.lock);

    totalConsumed += count;
    totalSum += sum;

    pthread_mutex_unlock(&buffer.lock);

    return NULL;
}

void abortBuffer()
{
    pthread_mutex_lock(&buffer.lock);

    buffer.aborted = 1;

    pthread_cond_broadcast(&buffer.spaceAvailable);
    pthread_cond_broadcast(&buffer.itemAvailable);

    pthread_mutex_unlock(&buffer.lock);
}

void destroyBuffer()
{
    pthread_cond_destroy(&buffer.spaceAvailable);
    pthread_cond_destroy(&buffer.itemAvailable);
    pthread_mutex_destroy(&buffer.lock);

    free(buffer.arr);
}

void distributeProducerWork(ProducerInfo producers[],
                            int values[], int n, int p)
{
    int portion = n / p;
    int remaining = n % p;
    int index = 0;

    for (int i = 0; i < p; i++)
    {
        int assigned = portion;

        if (i < remaining)
        {
            assigned++;
        }

        producers[i].values = values;
        producers[i].start = index;
        producers[i].end = index + assigned;

        index += assigned;
    }
}

void distributeConsumerWork(ConsumerInfo consumers[],
                            int n, int c)
{
    int portion = n / c;
    int remaining = n % c;

    for (int i = 0; i < c; i++)
    {
        consumers[i].items = portion;

        if (i < remaining)
        {
            consumers[i].items++;
        }
    }
}

int runThreads(int values[], int n, int p, int c)
{
    pthread_t producerThreads[MAX_THREADS];
    pthread_t consumerThreads[MAX_THREADS];

    ProducerInfo producers[MAX_THREADS];
    ConsumerInfo consumers[MAX_THREADS];

    int producerCount = 0;
    int consumerCount = 0;

    distributeProducerWork(producers, values, n, p);
    distributeConsumerWork(consumers, n, c);

    for (int i = 0; i < c; i++)
    {
        if (pthread_create(&consumerThreads[i], NULL,
                           consume, &consumers[i]) != 0)
        {
            abortBuffer();

            for (int j = 0; j < consumerCount; j++)
            {
                pthread_join(consumerThreads[j], NULL);
            }

            return 0;
        }

        consumerCount++;
    }

    for (int i = 0; i < p; i++)
    {
        if (pthread_create(&producerThreads[i], NULL,
                           produce, &producers[i]) != 0)
        {
            abortBuffer();

            for (int j = 0; j < producerCount; j++)
            {
                pthread_join(producerThreads[j], NULL);
            }

            for (int j = 0; j < consumerCount; j++)
            {
                pthread_join(consumerThreads[j], NULL);
            }

            return 0;
        }

        producerCount++;
    }

    for (int i = 0; i < producerCount; i++)
    {
        pthread_join(producerThreads[i], NULL);
    }

    for (int i = 0; i < consumerCount; i++)
    {
        pthread_join(consumerThreads[i], NULL);
    }

    return 1;
}

int main()
{
    int n, p, c, s;

    if (scanf("%d %d %d %d", &n, &p, &c, &s) != 4)
    {
        printf("invalid input\n");
        return 1;
    }

    if (n < 1 || n > 100000 ||
        p < 1 || p > 10 ||
        c < 1 || c > 10 ||
        s < 1 || s > 1000)
    {
        printf("invalid input\n");
        return 1;
    }

    int *values = malloc(n * sizeof(int));

    if (values == NULL)
    {
        printf("memory allocation failed\n");
        return 1;
    }

    for (int i = 0; i < n; i++)
    {
        if (scanf("%d", &values[i]) != 1 || values[i] <= 0)
        {
            printf("invalid input\n");
            free(values);
            return 1;
        }
    }

    if (!initializeBuffer(s))
    {
        printf("buffer initialization failed\n");
        free(values);
        return 1;
    }

    if (!runThreads(values, n, p, c))
    {
        printf("thread creation failed\n");

        destroyBuffer();
        free(values);

        return 1;
    }

    printf("Total elements consumed: %d\n", totalConsumed);
    printf("Sum of elements: %lld\n", totalSum);

    destroyBuffer();
    free(values);

    return 0;
}
