/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: hashtable.h
 * Author: Šimon Vraňan (xvranas00)
 * Description: Interface for the hash table with open addressing.
 */

#ifndef HASHTABLE_H
#define HASHTABLE_H

#include <stdbool.h>
#include <stdlib.h>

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

bool hash_table_init(HashTable *table, int capacity);
bool hash_table_insert(HashTable *table, char *key, void *data);
void *hash_table_find(HashTable *table, char *key);
void hash_table_destroy(HashTable *table, FreeFunc freeValue);
void hash_table_print(HashTable *table);

#endif // HASHTABLE_H