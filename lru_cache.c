#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INITIAL_SIZE 16
#define DATA_SIZE 100

typedef struct Node
{
    int key;
    char data[DATA_SIZE];
    struct Node *prev;
    struct Node *next;
} Node;

typedef struct HashMap
{
    int key;
    Node *node;
    struct HashMap *next;
} HashMap;

typedef struct Cache
{
    int capacity;
    int count;

    Node *head;
    Node *tail;

    HashMap **map;
    int mapSize;
    int mapCount;
} Cache;

int hash(int key, int size)
{
    return ((key % size) + size) % size;
}

Node *search(Cache *cache, int key)
{

    int index = hash(key, cache->mapSize);
    HashMap *temp = cache->map[index];

    while (temp != NULL)
    {

        if (temp->key == key)
            return temp->node;

        temp = temp->next;
    }
    return NULL;
}

int insertMap(Cache *cache, int key, Node *node)
{

    int index = hash(key, cache->mapSize);
    HashMap *entry = malloc(sizeof(HashMap));

    if (entry == NULL)
        return 0;

    entry->key = key;
    entry->node = node;

    entry->next = cache->map[index];
    cache->map[index] = entry;

    cache->mapCount++;
    return 1;
}

void deleteMap(Cache *cache, int key)
{

    int index = hash(key, cache->mapSize);

    HashMap *temp = cache->map[index];
    HashMap *prev = NULL;

    while (temp != NULL)
    {
        if (temp->key == key)
        {

            if (prev == NULL)
                cache->map[index] = temp->next;
            else
                prev->next = temp->next;

            free(temp);
            cache->mapCount--;

            return;
        }
        prev = temp;
        temp = temp->next;
    }
}

int resizeMap(Cache *cache)
{

    int newSize = cache->mapSize * 2;
    HashMap **newMap = calloc(newSize, sizeof(HashMap *));

    if (newMap == NULL)
        return 0;

    for (int i = 0; i < cache->mapSize; i++)
    {
        HashMap *temp = cache->map[i];

        while (temp != NULL)
        {
            HashMap *next = temp->next;

            int index = hash(temp->key, newSize);

            temp->next = newMap[index];
            newMap[index] = temp;
            temp = next;
        }
    }
    free(cache->map);

    cache->map = newMap;
    cache->mapSize = newSize;

    return 1;
}

void moveToFront(Cache *cache, Node *node)
{

    if (node == cache->head)
        return;

    if (node->prev != NULL)
        node->prev->next = node->next;

    if (node->next != NULL)
        node->next->prev = node->prev;

    if (node == cache->tail)
        cache->tail = node->prev;

    node->prev = NULL;
    node->next = cache->head;

    if (cache->head != NULL)
        cache->head->prev = node;

    cache->head = node;

    if (cache->tail == NULL)
        cache->tail = node;
}

Cache *createCache(int capacity)
{

    if (capacity <= 0)
    {
        printf("Invalid cache capacity\n");
        return NULL;
    }

    Cache *cache = malloc(sizeof(Cache));

    if (cache == NULL)
        return NULL;

    cache->capacity = capacity;
    cache->count = 0;

    cache->head = NULL;
    cache->tail = NULL;

    cache->mapSize = INITIAL_SIZE;
    cache->mapCount = 0;

    cache->map = calloc(cache->mapSize, sizeof(HashMap *));

    if (cache->map == NULL)
    {
        free(cache);
        return NULL;
    }
    return cache;
}

char *get(Cache *cache, int key)
{

    Node *node = search(cache, key);

    if (node == NULL)
        return NULL;

    moveToFront(cache, node);

    return node->data;
}

int put(Cache *cache, int key, const char *data)
{

    if (data == NULL || strlen(data) >= DATA_SIZE)
        return 0;

    Node *node = search(cache, key);

    if (node != NULL)
    {
        strcpy(node->data, data);
        moveToFront(cache, node);
        return 1;
    }

    if ((cache->mapCount + 1) * 4 > cache->mapSize * 3)
    {

        if (!resizeMap(cache))
            return 0;
    }

    node = malloc(sizeof(Node));

    if (node == NULL)
        return 0;

    node->key = key;
    strcpy(node->data, data);

    node->prev = NULL;
    node->next = NULL;

    if (!insertMap(cache, key, node))
    {
        free(node);
        return 0;
    }

    if (cache->count == cache->capacity)
    {

        Node *lru = cache->tail;
        deleteMap(cache, lru->key);
        cache->tail = lru->prev;

        if (cache->tail != NULL)
            cache->tail->next = NULL;
        else
            cache->head = NULL;

        free(lru);
        cache->count--;
    }

    node->next = cache->head;

    if (cache->head != NULL)
        cache->head->prev = node;

    cache->head = node;

    if (cache->tail == NULL)
        cache->tail = node;

    cache->count++;
    return 1;
}

void freeCache(Cache *cache)
{

    if (cache == NULL)
        return;

    Node *temp = cache->head;

    while (temp != NULL)
    {
        Node *next = temp->next;
        free(temp);
        temp = next;
    }

    for (int i = 0; i < cache->mapSize; i++)
    {
        HashMap *entry = cache->map[i];

        while (entry != NULL)
        {
            HashMap *next = entry->next;
            free(entry);
            entry = next;
        }
    }
    free(cache->map);
    free(cache);
}

int main()
{

    Cache *cache = NULL;

    char command[20];
    char data[DATA_SIZE];

    int capacity;
    int key;

    while (scanf("%19s", command) == 1)
    {

        if (strcmp(command, "createCache") == 0)
        {

            if (scanf("%d", &capacity) != 1)
                break;

            Cache *newCache = createCache(capacity);

            if (newCache != NULL)
            {
                freeCache(cache);
                cache = newCache;
            }
        }
        else if (strcmp(command, "put") == 0)
        {

            if (scanf("%d %99s", &key, data) != 2)
                break;

            if (cache != NULL)
                put(cache, key, data);
        }
        else if (strcmp(command, "get") == 0)
        {

            if (scanf("%d", &key) != 1)
                break;

            if (cache != NULL)
            {

                char *result = get(cache, key);

                if (result != NULL)
                    printf("%s\n", result);
                else
                    printf("NULL\n");
            }
            else
            {
                printf("NULL\n");
            }
        }
        else if (strcmp(command, "exit") == 0)
        {
            break;
        }
    }
    freeCache(cache);
    return 0;
}
