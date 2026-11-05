/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: hashtable.h
 * Author: Šimon Vraňan (xvranas00)
 * Description: Interface for the hash table with open addressing.
 */

#ifndef HASHTABLE_H
#define HASHTABLE_H

#include <stdbool.h>

typedef enum {
  HT_OK,
  HT_DUPLICATE_KEY,
  HT_MEMORY_FAIL,
  HT_INVALID_ARGUMENT
} HashTableReturn;
typedef struct {
  char *key;
  void *value;
} HashTableElement;

typedef struct {
  HashTableElement *elementArray;
  int capacity;
  int count;
} HashTable;

typedef void (*FreeFunc)(void *);

HashTableReturn hash_table_init(HashTable *table, int capacity);
HashTableReturn hash_table_insert(HashTable *table, const char *key,
                                  void *data);
void *hash_table_find(HashTable *table, const char *key);
void hash_table_destroy(HashTable *table, FreeFunc freeValue);
void hash_table_print(HashTable *table);

#endif // HASHTABLE_H