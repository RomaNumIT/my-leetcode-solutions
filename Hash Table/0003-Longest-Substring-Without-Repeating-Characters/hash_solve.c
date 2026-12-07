#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>

#define MIN_HT_SIZE 4

//Перечисление для статусов завершения функций
typedef enum {
  OK = 0,
  ERR_MEM = 1,
  ERR_INPUT = 2,
  ERR_OUTPUT = 3,
  ERR_NULL = 4,
  ERR_OVERFLOW = 5,
  ERR_EMPTY = 6,
  ERR_ALREADY_INIT = 7,
  ERR_ALREADY_ADDED = 8,
  ERR_NOT_EXIST = 9,
} Status;

//Структура для вектора для значений с одинаковыми хеш-значениями
struct HashBucket{
    int *data; //Хранящиеся значения
    size_t capacity; //Размер вектора
    size_t count; //Число добавленных элементов
};

typedef struct HashBucket HashBucket;

//Инициализация вектора
Status bucket_init(HashBucket **hb){
    //Если указатель на указатель на бакет пустой
    if (hb == NULL)
        return ERR_NULL;
    //Уже инициализован
    if (*hb != NULL)
        return ERR_ALREADY_INIT;

    //Выделяем память под указатель
    HashBucket *new_hb = malloc(sizeof(*new_hb));
    if (new_hb == NULL)
        return ERR_MEM;
    //Выделяем память под данные
    int *data = malloc(0);

    //Устанавливаем поля
    new_hb->data = data;
    new_hb->capacity = 0;
    new_hb->count = 0;

    //Закрепляем указатель
    *hb = new_hb;
    return OK;
}

//Получение индекса элемента в корзине
Status get_index_in_bucket(const HashBucket *hb, int val, size_t *out, bool *found){
    //Подан пустой указатель
    if (hb == NULL || out == NULL || found == NULL)
        return ERR_NULL;
    //Ищим этот элемент в таблице
    for (size_t i = 0; i < hb->count; i++)
        if (hb->data[i] == val){
            *out = i;
            *found = true;
            return OK;
        }
    *found = false;
    return OK;
}

//Сдвигаем элементы влево в корзине до индекса элемента на удаление
Status shift_bucket(HashBucket *hb, size_t index){
    //Пустой указатель
    if (hb == NULL)
        return ERR_NULL;
    //Не валидный индекс
    if (index >= hb->count)
        return ERR_INPUT;
    //Делаем сдвиг
    for (size_t i = index; i + 1 < hb->count; i++)
        hb->data[i] = hb->data[i + 1];
    return OK;
}

//Проверка, что места хватит для ещё одного элемента и расширение при необходимости
Status expand_if_necessary(HashBucket *hb){
    //Подан пустой указатель
    if (hb == NULL)
        return ERR_NULL;

    //Если места хватает, то ок
    if (hb->count < hb->capacity)
        return OK;
    
    //Проверяем, что необходимый размер допустим
    if (hb->capacity > SIZE_MAX / 2)
        return ERR_OVERFLOW;

    //Расширяем вектор
    size_t new_capacity = (hb->capacity > 0)? hb->capacity * 2 : 1;
    int *data = realloc(hb->data, new_capacity * sizeof(*data));
    if (data == NULL)
        return ERR_MEM;

    //Устанавливаем поля
    hb->data = data;
    hb->capacity = new_capacity;
    return OK;
}

//Добавление элемента в вектор, если он уникальный
Status bucket_add(HashBucket *hb, int val){
    //Подан пустой указатель
    if (hb == NULL)
        return ERR_NULL;
    
    //Если элемент уже добавлен, то заканчиваем
    size_t index = 0; bool found = false;
    Status status = get_index_in_bucket(hb, val, &index, &found);
    if (status != OK)
        return status;
    if (found)
        return ERR_ALREADY_ADDED;

    //Расширяем вектор, если нужно
    status = expand_if_necessary(hb);
    if (status != OK)
        return status;
    
    //Добавляем новый элемент
    hb->data[hb->count++] = val;
    return OK;
}

//Удаление элемента из корзины
Status bucket_remove(HashBucket *hb, int val){
    //Подан пустой указатель
    if (hb == NULL)
        return ERR_NULL;

    //Если есть, то удаляем его со сдвигом
    size_t index = 0; bool found = false;
    Status status = get_index_in_bucket(hb, val, &index, &found);
    if (status != OK)
        return status;
    //Нет такого элемента в корзине
    if (!found) 
        return ERR_NOT_EXIST;

    //Удаляем этот элемент
    status = shift_bucket(hb, index);
    if (status != OK)
        return status;
    hb->count--;
    return OK;
}

//Очистка вектора
Status bucket_free(HashBucket **hb){
    //Подан пустой указатель
    if (hb == NULL)
        return ERR_NULL;
    //Уже освобождено
    if (*hb == NULL)
        return OK;
    //Очищаем память
    free((*hb)->data);
    free(*hb);
    *hb = NULL;
    return OK;
}

//Структура для хеш-таблицы
struct HashTable{
    HashBucket **buckets; //Указатель на указатели на вектор значений с одинаковыми 
    size_t capacity; //Размер таблицы
    size_t count; //Число элементов добавленных в таблицу
};

typedef struct HashTable HashTable;

//Очистка всех корзин таблицы
Status ht_buckets_free(HashTable *ht){
    //Подан пустой указатель
    if (ht == NULL)
        return ERR_NULL;
    //Уже очищено
    if (ht->buckets == NULL)
        return OK;
    //Очищаем последовательно все корзины
    for (size_t i = 0; i < ht->capacity; i++)
        bucket_free(&ht->buckets[i]);
    free(ht->buckets);
    //Зачищаем поля
    ht->buckets = NULL;
    ht->capacity = 0;
    ht->count = 0;
    return OK;
}

//Очистка хеш-таблицы
Status ht_free(HashTable **ht){
    //Пустой указатель
    if (ht == NULL)
        return ERR_NULL;
    //Память уже очищена
    if (*ht == NULL)
        return OK;

    //Очищаем память корзин
    Status status = ht_buckets_free(*ht);
    if (status != OK)
        return status;
    //Очищаем саму таблицу и зачищаем указатель на неё
    free(*ht);
    *ht = NULL;
    return OK;
}

//Инициализация хеш-таблицы
Status ht_init(HashTable **ht, size_t initial_capacity){
    //Если указатель на указатель на таблицу пустой
    if (ht == NULL)
        return ERR_NULL;
    //Если уже инициализована таблица, то выходим
    if (*ht != NULL)
        return ERR_ALREADY_INIT;
    //Нельзя инициализировать маленькую таблицу
    if (initial_capacity < MIN_HT_SIZE)
        return ERR_INPUT;

    //Выделяем память под таблицу
    HashTable *new_ht = calloc(1, sizeof(*new_ht));
    if (new_ht == NULL)
        return ERR_MEM;

    //Теперь выделяем память под указатель на корзины таблицы
    HashBucket **buckets = calloc(initial_capacity, sizeof(*buckets));
    if (buckets == NULL){
        free(new_ht);
        return ERR_MEM;
    }

    //Выделяем память под каждую корзину
    for (size_t i = 0; i < initial_capacity; i++){
        Status status = bucket_init(&buckets[i]);
        if (status != OK){
            for (size_t j = 0; j < i; j++)
                bucket_free(&buckets[j]);
            free(buckets);
            free(new_ht);
            return status;
        }
    }

    //Устанавливаем поля у таблицы
    new_ht->capacity = initial_capacity;
    new_ht->buckets = buckets;
    new_ht->count = 0;

    //Присваиваем указатель на эту таблицу
    *ht = new_ht;
    return OK;
}

//Функция для нахождения хеш-значения int
Status ht_int_hash(int key, size_t capacity, size_t *out){
    //Подан пустой указатель
    if (out == NULL)
        return ERR_NULL;
    //Не валидное кол-во элементов в таблице
    if (capacity == 0)
        return ERR_INPUT;
    *out = (((size_t)key) * 2654435761u) % capacity;
    return OK;
}

//Функция для нахождения хеш-значения строки
Status ht_str_hash(const char *str, size_t capacity, size_t *out){
    //Подан пустой указатель
    if (str == NULL || out == NULL)
        return ERR_NULL;
    //Не валидное кол-во элементов в таблице
    if (capacity == 0)
        return ERR_INPUT;
    size_t hash = 5381;
    for (const unsigned char *p = (const unsigned char *)str; *p; p++)
        hash = hash * 33 + *p;
    *out = hash % capacity;
    return OK;
}

//Прототип для данной функции
Status ht_int_insert(HashTable **ht, int val, bool rehash);

//Перехеширование таблицы
Status ht_rehash_if_necessary(HashTable **ht, bool grow){
    //Подан пустой указатель
    if (ht == NULL || *ht == NULL)
        return ERR_NULL;
    
    //Проверяем, что следующий размер допустим
    size_t new_capacity = (*ht)->capacity;
    if (grow){
        //Увеличение не требуется
        if ((double)(*ht)->count / (*ht)->capacity <= 0.75)
            return OK;
        //Новый размер не валидный
        if ((*ht)->capacity > SIZE_MAX / 2)
            return ERR_OVERFLOW;
        new_capacity = (*ht)->capacity * 2;
    }
    else{
        //Уменьшение размера не требуется
        if ((double)(*ht)->count / (*ht)->capacity >= 0.25 || (*ht)->capacity / 2 < MIN_HT_SIZE)
            return OK;
        new_capacity = (*ht)->capacity / 2;
    }
        
    //Создаём новую таблицу с большим размером
    HashTable *new_ht = NULL;
    Status status = ht_init(&new_ht, new_capacity);
    if (status != OK)
        return status;

    //Перекладываем все значения из предыдущей таблицы
    for (size_t i = 0; i < (*ht)->capacity; i++)
        for (size_t j = 0; j < (*ht)->buckets[i]->count; j++){
            status = ht_int_insert(&new_ht, (*ht)->buckets[i]->data[j], false);
            if (status != OK){
                ht_free(&new_ht);
                return status;
            }
        }

    //Сохраняем указатель на старую таблицу, перевешиваем и очищаем
    HashTable *temp = *ht;
    *ht = new_ht;
    ht_free(&temp);
    return OK;
}

//Добавление int в таблицу 
Status ht_int_insert(HashTable **ht, int val, bool rehash){
    //Подан пустой указатель
    if (ht == NULL || *ht == NULL)
        return ERR_NULL;
    //Получаем индекс в таблицы этого значения
    size_t idx = 0;
    Status status = ht_int_hash(val, (*ht)->capacity, &idx);
    if (status != OK)
        return status;
    //Добавляем его в соответствующую корзину
    status = bucket_add((*ht)->buckets[idx], val);
    if (status != OK)
        return status;
    (*ht)->count++;
    //Если стоит флаг на добавление с рехешем, то проверяем, что не слишком много элементов в таблице и делаем рехеш при необходимости
    if (rehash)
        return ht_rehash_if_necessary(ht, true);
    return OK;
}

//Проверка, что элемент содержиться в таблице
Status ht_int_contains(const HashTable *ht, int val, bool *out){
    //Подан пустой указатель
    if (ht == NULL || out == NULL)
        return ERR_NULL;
    
    //Получаем индекс в таблицы этого значения
    size_t bucket_idx = 0;
    Status status = ht_int_hash(val, ht->capacity, &bucket_idx);
    if (status != OK)
        return status;
    
    //Получаем индекс его в корзине, если он там есть
    size_t idx_buck = 0; bool found = false;
    status = get_index_in_bucket(ht->buckets[bucket_idx], val, &idx_buck, &found);
    if (status != OK)
        return status;

    //Записываем результат
    *out = found;
    return OK;
}

//Убираем элемент из таблицы
Status ht_int_remove(HashTable **ht, int val, bool rehash){
    //Подан пустой указатель
    if (ht == NULL || *ht == NULL)
        return ERR_NULL;
    
    //Получаем индекс в таблицы этого значения
    size_t bucket_idx = 0;
    Status status = ht_int_hash(val, (*ht)->capacity, &bucket_idx);
    if (status != OK)
        return status;

    //Удаляем этот элемент из корзины
    status = bucket_remove((*ht)->buckets[bucket_idx], val);
    if (status != OK)
        return status;
    (*ht)->count--;

    // shrink при необходимости
    if (rehash)
        return ht_rehash_if_necessary(ht, false);   
    return OK;
}

//Поиск длины наибольшей подстроки из уникальных символов
int lengthOfLongestSubstring(char *s){
    //Подан пустой указатель
    if (s == NULL)
        return ERR_NULL;

    //Инициализируем хеш-таблицу для символов в подстроке
    HashTable *ht = NULL;
    Status status = ht_init(&ht, MIN_HT_SIZE);
    if (status != OK)
        return status;

    //Идём по строке с двумя указателями, которые указывают на начало и конец подстроки
    size_t l = 0, r = 0, max_len = 0;
    while (s[r] != '\0'){
        //Проверяем, содержиться ли текущий символ в таблице
        bool found = false;
        status = ht_int_contains(ht, s[r], &found);
        if (status != OK){
            ht_free(&ht);
            return status;
        }

        //Если не содержиться, то добавляем его в таблицу и скипаем
        if (!found){
            status = ht_int_insert(&ht, s[r], true);
            if (status != OK){
                ht_free(&ht);
                return status;
            }
            r++;
            continue;
        }

        //Обновляем максимальную длину подстроки
        max_len = (r - l > max_len)? r - l: max_len;

        //Ищим совпадающий элемент, и убираем лишние символы из таблицы, для корректного поиска следующей подстроки
        for (; s[l] != s[r]; l++){
            status = ht_int_remove(&ht, s[l], true);
            if (status != OK){
                ht_free(&ht);
                return status;
            }
        }
        l++; r++; //Сдвигаем указатели для поиска следующей подстроки
    }
    
    //Краевой случай, когда последняя подстрока состоит из уникальных символов
    max_len = (r - l > max_len)? r - l: max_len;

    //Очищаем таблицу и возвращаем найденное значение
    ht_free(&ht);
    return max_len;
}