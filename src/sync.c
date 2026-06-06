#include "oslab.h"

#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define BUFFER_SIZE 5
#define PRODUCER_COUNT 2
#define CONSUMER_COUNT 2
#define ITEMS_PER_PRODUCER 5

static int buffer[BUFFER_SIZE];
static int in_pos;
static int out_pos;
static int next_item;
static pthread_mutex_t pc_mutex;
static sem_t empty_sem;
static sem_t full_sem;

static void sleep_ms(long ms)
{
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

static void *producer_thread(void *arg)
{
    int id = *(int *)arg;
    int i;
    for (i = 0; i < ITEMS_PER_PRODUCER; i++) {
        int item;
        sem_wait(&empty_sem);
        pthread_mutex_lock(&pc_mutex);

        item = ++next_item;
        buffer[in_pos] = item;
        printf("Producer %d produced item %d at slot %d\n", id, item, in_pos);
        in_pos = (in_pos + 1) % BUFFER_SIZE;

        pthread_mutex_unlock(&pc_mutex);
        sem_post(&full_sem);
        sleep_ms(40);
    }
    return NULL;
}

static void *consumer_thread(void *arg)
{
    int id = *(int *)arg;
    int total = PRODUCER_COUNT * ITEMS_PER_PRODUCER / CONSUMER_COUNT;
    int i;
    for (i = 0; i < total; i++) {
        int item;
        sem_wait(&full_sem);
        pthread_mutex_lock(&pc_mutex);

        item = buffer[out_pos];
        printf("Consumer %d consumed item %d from slot %d\n", id, item, out_pos);
        out_pos = (out_pos + 1) % BUFFER_SIZE;

        pthread_mutex_unlock(&pc_mutex);
        sem_post(&empty_sem);
        sleep_ms(70);
    }
    return NULL;
}

int run_sync_pc(void)
{
    pthread_t producers[PRODUCER_COUNT];
    pthread_t consumers[CONSUMER_COUNT];
    int producer_ids[PRODUCER_COUNT];
    int consumer_ids[CONSUMER_COUNT];
    int i;

    in_pos = 0;
    out_pos = 0;
    next_item = 0;

    if (pthread_mutex_init(&pc_mutex, NULL) != 0 ||
        sem_init(&empty_sem, 0, BUFFER_SIZE) != 0 ||
        sem_init(&full_sem, 0, 0) != 0) {
        fprintf(stderr, "Failed to initialize synchronization objects\n");
        return 1;
    }

    printf("=== Producer-Consumer Bounded Buffer ===\n");
    printf("Buffer size=%d, producers=%d, consumers=%d\n",
           BUFFER_SIZE, PRODUCER_COUNT, CONSUMER_COUNT);

    for (i = 0; i < PRODUCER_COUNT; i++) {
        producer_ids[i] = i + 1;
        pthread_create(&producers[i], NULL, producer_thread, &producer_ids[i]);
    }
    for (i = 0; i < CONSUMER_COUNT; i++) {
        consumer_ids[i] = i + 1;
        pthread_create(&consumers[i], NULL, consumer_thread, &consumer_ids[i]);
    }

    for (i = 0; i < PRODUCER_COUNT; i++) {
        pthread_join(producers[i], NULL);
    }
    for (i = 0; i < CONSUMER_COUNT; i++) {
        pthread_join(consumers[i], NULL);
    }

    sem_destroy(&empty_sem);
    sem_destroy(&full_sem);
    pthread_mutex_destroy(&pc_mutex);
    printf("Producer-consumer demo finished.\n");
    return 0;
}

#define READER_COUNT 3
#define WRITER_COUNT 2
#define RW_ROUNDS 3

static sem_t rw_sem;
static pthread_mutex_t read_count_mutex;
static int read_count;
static int shared_value;

static void *reader_thread(void *arg)
{
    int id = *(int *)arg;
    int i;
    for (i = 0; i < RW_ROUNDS; i++) {
        int active_readers;
        pthread_mutex_lock(&read_count_mutex);
        read_count++;
        active_readers = read_count;
        if (read_count == 1) {
            sem_wait(&rw_sem);
        }
        pthread_mutex_unlock(&read_count_mutex);

        printf("Reader %d reads value %d (active readers=%d)\n", id, shared_value, active_readers);
        sleep_ms(50);

        pthread_mutex_lock(&read_count_mutex);
        read_count--;
        if (read_count == 0) {
            sem_post(&rw_sem);
        }
        pthread_mutex_unlock(&read_count_mutex);
        sleep_ms(30);
    }
    return NULL;
}

static void *writer_thread(void *arg)
{
    int id = *(int *)arg;
    int i;
    for (i = 0; i < RW_ROUNDS; i++) {
        sem_wait(&rw_sem);
        shared_value++;
        printf("Writer %d writes value %d\n", id, shared_value);
        sleep_ms(80);
        sem_post(&rw_sem);
        sleep_ms(60);
    }
    return NULL;
}

int run_sync_rw(void)
{
    pthread_t readers[READER_COUNT];
    pthread_t writers[WRITER_COUNT];
    int reader_ids[READER_COUNT];
    int writer_ids[WRITER_COUNT];
    int i;

    read_count = 0;
    shared_value = 0;
    if (pthread_mutex_init(&read_count_mutex, NULL) != 0 || sem_init(&rw_sem, 0, 1) != 0) {
        fprintf(stderr, "Failed to initialize synchronization objects\n");
        return 1;
    }

    printf("=== Readers-Writers (reader preference) ===\n");
    for (i = 0; i < READER_COUNT; i++) {
        reader_ids[i] = i + 1;
        pthread_create(&readers[i], NULL, reader_thread, &reader_ids[i]);
    }
    for (i = 0; i < WRITER_COUNT; i++) {
        writer_ids[i] = i + 1;
        pthread_create(&writers[i], NULL, writer_thread, &writer_ids[i]);
    }

    for (i = 0; i < READER_COUNT; i++) {
        pthread_join(readers[i], NULL);
    }
    for (i = 0; i < WRITER_COUNT; i++) {
        pthread_join(writers[i], NULL);
    }

    sem_destroy(&rw_sem);
    pthread_mutex_destroy(&read_count_mutex);
    printf("Readers-writers demo finished. Final value=%d\n", shared_value);
    return 0;
}
