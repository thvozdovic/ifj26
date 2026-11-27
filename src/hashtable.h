/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: hashtable.h
 * Author: Šimon Vraňan (xvranas00)
 * Description: Interface for the hash table with open addressing.
 */

#ifndef HASHTABLE_H
#define HASHTABLE_H

/** @brief Return codes of the hash table functions */
typedef enum {
  HT_OK,
  HT_DUPLICATE_KEY,
  HT_MEMORY_FAIL,
  HT_INVALID_ARGUMENT
} HashTableReturn;

/** @brief One item of the hashtable */
typedef struct {
  char *key;
  void *value;
} HashTableElement;

/** @brief Hashtable struct containing the array, capacity, and current count of
 * used positions. */
typedef struct {
  HashTableElement *elementArray;
  int capacity;
  int count;
} HashTable;

/** @brief Function that frees a stored value. The caller creates the exact
 * implementation of this function. */
typedef void (*FreeFunc)(void *);

/**
 * @brief Initializes an empty hashtable.
 *
 * @param table    table to initialize
 * @param capacity initial number of slots
 * @returns HT_OK on success
 * HT_INVALID_ARGUMENT on capacity <= 0 or @p table is NULL
 * HT_MEMORY_FAIL on calloc array failure
 */
HashTableReturn hash_table_init(HashTable *table, int capacity);

/**
 * @brief Inputs data under a key.
 *
 * The table resizes when it gets too full (70% capapacity).
 *
 * @param table table to insert into
 * @param key   key, the table stores its own copy
 * @param data  data to store, not owned by the table, must not be NULL
 * @returns HT_OK on success
 * HT_DUPLICATE_KEY if @p key is already in the table
 * HT_INVALID_ARGUMENT if @p table, @p key or @p data is NULL
 * HT_MEMORY_FAIL on allocation failure of the bigger array or the key copy
 */
HashTableReturn hash_table_insert(HashTable *table, const char *key,
                                  void *data);

/**
 * @brief Finds the data stored under key.
 *
 * @param table table to search
 * @param key   key to find
 * @returns the stored data on success
 * NULL if @p key is not in the table, @p table or @p key is NULL, or the
 * table is not initialised
 */
void *hash_table_find(HashTable *table, const char *key);

/**
 * @brief Frees the table and all its keys.
 *
 * Returns if @p table is NULL.
 *
 * @param table     table to free
 * @param freeValue function that frees each value, NULL keeps the values
 */
void hash_table_destroy(HashTable *table, FreeFunc freeValue);

/**
 * @brief Debug print of all items to stdout.
 *
 * Returns if @p table is NULL.
 *
 * @param table table to print
 */
void hash_table_print(HashTable *table);

#endif // HASHTABLE_H
