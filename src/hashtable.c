/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: hashtable.c
 * Author: Šimon Vraňan (xvranas00)
 * Description: Hash table with open addressing
 */

#include "hashtable.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BASE_HASH_VALUE 5381 // djb2
#define HASH_MULTIPLIER 33   // djb2

/*
 * Uses the djb2 algorithm by Daniel J. Bernstein (first posted to
 * comp.lang.c, 1991): hash = hash * 33 + c, starting from 5381.
 * Source: http://www.cse.yorku.ca/~oz/hash.html
 * Chosen for its simplicity, speed and good distribution.
 */
static size_t hash(const char *key) {
  size_t length = strlen(key);
  size_t hashValue = BASE_HASH_VALUE;
  for (size_t i = 0; i < length; i++) {
    hashValue = hashValue * HASH_MULTIPLIER + (unsigned char)key[i];
  }
  return hashValue;
}

HashTableReturn hash_table_init(HashTable *table, int capacity) {
  if ((table == NULL) || (capacity < 1)) {
    return HT_INVALID_ARGUMENT;
  }
  table->capacity = capacity;
  table->elementArray = calloc(table->capacity, sizeof(HashTableElement));
  if (table->elementArray == NULL) {
    table->capacity = 0;
    return HT_MEMORY_FAIL;
  }
  table->count = 0;
  return HT_OK;
}

/**
 * @brief Moves all items into a bigger array.
 *
 * Every item is inserted and hashed again, because the items position depends
 * on the capacity. On failure the table is restored to its old array.
 *
 * @param table       table to resize
 * @param newCapacity new capacity for the array, must be bigger than the item
 * count
 * @returns HT_OK on success
 * HT_INVALID_ARGUMENT if @p table is NULL or @p newCapacity is not bigger
 * than the item count
 * HT_MEMORY_FAIL on allocation failure of the new array or a key copy
 */
static HashTableReturn hash_table_resize(HashTable *table, int newCapacity) {
  if ((table == NULL) || (newCapacity <= table->count)) {
    return HT_INVALID_ARGUMENT;
  }
  HashTableElement *newArray = calloc(newCapacity, sizeof(HashTableElement));
  if (newArray == NULL) {
    return HT_MEMORY_FAIL;
  }

  HashTableElement *oldArray = table->elementArray;
  int oldCapacity = table->capacity;
  int oldCount = table->count;

  table->elementArray = newArray;
  table->capacity = newCapacity;
  table->count = 0;

  for (int i = 0; i < oldCapacity; i++) {
    if (oldArray[i].key != NULL) {
      HashTableReturn errorCode =
          hash_table_insert(table, oldArray[i].key, oldArray[i].value);
      if (errorCode != HT_OK) {
        for (int j = 0; j < newCapacity; j++) {
          free(newArray[j].key);
        }
        free(newArray);
        table->elementArray = oldArray;
        table->capacity = oldCapacity;
        table->count = oldCount;
        return errorCode;
      }
    }
  }
  for (int i = 0; i < oldCapacity; i++) {
    free(oldArray[i].key);
  }
  free(oldArray);
  return HT_OK;
}

HashTableReturn hash_table_insert(HashTable *table, const char *key,
                                  void *data) {
  if ((table == NULL) || (key == NULL) || (data == NULL)) {
    return HT_INVALID_ARGUMENT;
  }
  if (((table->count + 1) * 100) > (table->capacity * 70)) {
    HashTableReturn errorCode = hash_table_resize(table, table->capacity * 2);
    if (errorCode != HT_OK) {
      return errorCode;
    }
  }

  size_t hashVal = hash(key);
  size_t hashTablePos = hashVal % table->capacity;
  while (table->elementArray[hashTablePos].key != NULL) {
    if ((strcmp(table->elementArray[hashTablePos].key, key)) == 0) {
      return HT_DUPLICATE_KEY;
    }
    hashTablePos = (hashTablePos + 1) % table->capacity;
  }

  char *keyCopy = malloc(strlen(key) + 1);
  if (keyCopy == NULL) {
    return HT_MEMORY_FAIL;
  }
  strcpy(keyCopy, key);

  table->elementArray[hashTablePos].key = keyCopy;
  table->elementArray[hashTablePos].value = data;
  table->count++;
  return HT_OK;
}

void *hash_table_find(HashTable *table, const char *key) {
  if ((table == NULL) || (key == NULL) || (table->capacity == 0)) {
    return NULL;
  }
  size_t hashVal = hash(key);
  size_t hashTablePos = hashVal % table->capacity;
  while (table->elementArray[hashTablePos].key != NULL) {
    if ((strcmp(table->elementArray[hashTablePos].key, key)) == 0) {
      return table->elementArray[hashTablePos].value;
    }
    hashTablePos = (hashTablePos + 1) % table->capacity;
  }
  return NULL;
}

void hash_table_destroy(HashTable *table, FreeFunc freeValue) {
  if (table == NULL) {
    return;
  }
  for (int i = 0; i < table->capacity; i++) {
    HashTableElement item = table->elementArray[i];
    if (item.key != NULL) {
      free(item.key);
      if (freeValue != NULL) {
        freeValue(item.value);
      }
    }
  }
  free(table->elementArray);
  table->elementArray = NULL;
  table->capacity = 0;
  table->count = 0;
}

void hash_table_print(HashTable *table) {
  if (table == NULL) {
    return;
  }
  printf("Start\n");
  for (int i = 0; i < table->capacity; i++) {
    const char *key = table->elementArray[i].key;
    if (key == NULL) {
      key = "(empty)";
    }
    printf("%i: %s\n", i, key);
  }
  printf("End\n");
}