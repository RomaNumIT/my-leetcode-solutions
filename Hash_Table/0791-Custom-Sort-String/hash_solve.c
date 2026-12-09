#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#define MIN_HT_SIZE 4
#define BUF_SIZE 256

//Перечисление для статусов завершения функций
typedef enum {
  OK = 0,
  ERR_MEM,
  ERR_INPUT,
  ERR_OUTPUT,
  ERR_NULL,
  ERR_OVERFLOW,
  ERR_EMPTY,
  ERR_ALREADY_INIT,
  ERR_ALREADY_ADDED,
  ERR_NOT_EXIST,
} Status;

//Состояния ячейки таблицы
typedef enum{
    EMPTY = 0,
    FULL,
    DELETED
} SlotState;

//Структура для ячейки таблицы
typedef struct HashSlot{
    int key; //Ключ
    int value; //Значение
    SlotState state; //Состояние ячейки
} HashSlot;

//Структура для хеш-таблицы
typedef struct HashTable{
    HashSlot *slots; //Указатель на ячейки таблицы
    size_t capacity; //Размер таблицы
    size_t count; //Число элементов добавленных в таблицу
} HashTable;

//Очистка хеш-таблицы
Status ht_free(HashTable **ht){
    //Пустой указатель
    if (ht == NULL)
        return ERR_NULL;
    //Память уже очищена
    if (*ht == NULL)
        return OK;

    //Очищаем память корзин, саму таблицу и зачищаем указатель
    free((*ht)->slots);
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
    HashSlot *slots = calloc(initial_capacity, sizeof(*slots));
    if (slots == NULL){
        free(new_ht);
        return ERR_MEM;
    }

    //Устанавливаем поля у таблицы
    new_ht->capacity = initial_capacity;
    new_ht->slots = slots;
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

//Прототип для данной функции
Status ht_insert(HashTable **ht, int key, int val, bool rehash);

//Перехеширование таблицы
Status ht_rehash_if_necessary(HashTable **ht, bool grow){
    //Подан пустой указатель
    if (ht == NULL || *ht == NULL)
        return ERR_NULL;
    
    //Проверяем, что следующий размер допустим
    size_t new_capacity = (*ht)->capacity;
    if (grow){
        //Увеличение не требуется
        if ((double)(*ht)->count / (*ht)->capacity <= 0.7)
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
        
    //Создаём новую таблицу с новым размером
    HashTable *new_ht = NULL;
    Status status = ht_init(&new_ht, new_capacity);
    if (status != OK)
        return status;

    //Перекладываем все значения из предыдущей таблицы
    for (size_t i = 0; i < (*ht)->capacity; i++){
        //Если пустая ячейка, то скипаем
        if ((*ht)->slots[i].state != FULL)
            continue;
        //Добавляем заполненную ячейку в новую таблицу
        status = ht_insert(&new_ht, (*ht)->slots[i].key, (*ht)->slots[i].value, false);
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

//Добавление ключ-значения в таблицу 
Status ht_insert(HashTable **ht, int key, int val, bool rehash){
    //Подан пустой указатель
    if (ht == NULL || *ht == NULL)
        return ERR_NULL;
    
    //Если стоит флаг на добавление с рехешем, то проверяем, что не слишком много элементов в таблице и делаем рехеш при необходимости
    if (rehash){
        Status st = ht_rehash_if_necessary(ht, true);
        if (st != OK)    
            return st;
    }

    //Получаем индекс в таблицы этого значения
    size_t idx = 0;
    Status status = ht_int_hash(key, (*ht)->capacity, &idx);
    if (status != OK)
        return status;

    //Ищим ближайшую справа пустую ячейку
    size_t curr_idx = idx, empty_idx = SIZE_MAX;
    while ((*ht)->slots[curr_idx].state != EMPTY){
        if ((*ht)->slots[curr_idx].key == key && (*ht)->slots[curr_idx].state == FULL)
            break;
        if (empty_idx == SIZE_MAX && (*ht)->slots[curr_idx].state == DELETED)
            empty_idx = curr_idx;
        curr_idx = (curr_idx + 1) % (*ht)->capacity;
    }

    //Обновляем кол-во добавленных элементо в таблице
    bool is_update = ((*ht)->slots[curr_idx].state == FULL &&
                  (*ht)->slots[curr_idx].key == key);

    if (empty_idx != SIZE_MAX && (!((*ht)->slots[curr_idx].key == key && (*ht)->slots[curr_idx].state == FULL)))
        curr_idx = empty_idx;

    //Вставляем в пустую ячейку ключ-значение
    (*ht)->slots[curr_idx].state = FULL;
    (*ht)->slots[curr_idx].key = key;
    (*ht)->slots[curr_idx].value = val;

    if (!is_update)
        (*ht)->count++;
    return OK;
}

//Получение значения по ключу
Status ht_get_value(const HashTable *ht, int key, int *out){
    //Подан пустой указатель
    if (ht == NULL || out == NULL)
        return ERR_NULL;
    
    //Получаем индекс в таблицы этого значения
    size_t idx = 0;
    Status status = ht_int_hash(key, ht->capacity, &idx);
    if (status != OK)
        return status;
    
    //Ищим ячейку с данным ключом
    while (ht->slots[idx].state != EMPTY){
        if (ht->slots[idx].key != key && ht->slots[idx].state == FULL){
            idx = (idx + 1) % ht->capacity;
            continue;
        }
        break;
    }

    //Если не нашли
    if (ht->slots[idx].key != key || ht->slots[idx].state != FULL)
        return ERR_NOT_EXIST;

    //Если нашли:
    *out = ht->slots[idx].value;
    return OK;
}

//Проверка, что ключ содержиться в таблице
Status ht_contains(const HashTable *ht, int key, bool *out){
    //Подан пустой указатель
    if (ht == NULL || out == NULL)
        return ERR_NULL;
    
    //Получаем индекс в таблицы этого значения
    size_t idx = 0; int value = 0;
    Status status = ht_get_value(ht, key, &value);
    if (status != OK){
        if (status == ERR_NOT_EXIST){
            *out = false;
            return OK;
        }
        return status;
    }

    //Если нашли
    *out = true;
    return OK;
}

//Увеличение значения по ключу
Status ht_increment(HashTable **ht, int key) {
    if (ht == NULL || *ht == NULL)
        return ERR_NULL;

    int value = 0;
    Status st = ht_get_value(*ht, key, &value);
    if (st == ERR_NOT_EXIST) {
        return ht_insert(ht, key, 1, true);
    }
    if (st != OK)
        return st;
    return ht_insert(ht, key, value + 1, false);
}

//Убираем элемент из таблицы
Status ht_remove(HashTable **ht, int key, bool rehash){
    //Подан пустой указатель
    if (ht == NULL || *ht == NULL)
        return ERR_NULL;
    
    //Получаем индекс в таблицы этого значения
    size_t idx = 0;
    Status status = ht_int_hash(key, (*ht)->capacity, &idx);
    if (status != OK)
        return status;

    //Ищим ячейку с данным ключом
    while ((*ht)->slots[idx].state != EMPTY){
        if ((*ht)->slots[idx].key != key && (*ht)->slots[idx].state == FULL){
            idx = (idx + 1) % (*ht)->capacity;
            continue;
        }
        break;
    }
    //Нет данного элемента в таблице
    if ((*ht)->slots[idx].key != key || (*ht)->slots[idx].state != FULL)
        return ERR_NOT_EXIST;

    //Иначе удаляем его
    (*ht)->slots[idx].key = 0;
    (*ht)->slots[idx].value = 0;
    (*ht)->slots[idx].state = DELETED;

    //Обновляем кол-во элементов в таблице
    (*ht)->count--;

    //Shrink при необходимости
    if (rehash)
        return ht_rehash_if_necessary(ht, false);   
    return OK;
}

//Структура для карты символов
typedef struct CharSet{
    bool *data;
    size_t capacity; //Размер алфавита
} CharSet;

//Инициализация карты символов
Status init_cs(CharSet *cs){
    if (cs == NULL)
        return ERR_NULL;    
    
    cs->data = NULL;
    cs->capacity = 0;

    bool *data = calloc(BUF_SIZE, sizeof(*data));
    if (data == NULL)
        return ERR_MEM;
    cs->capacity = BUF_SIZE;
    cs->data = data;
    return OK;
}

//Очистка памяти карты символов
void free_cs(CharSet *cs){
    if (cs == NULL) 
        return;
    free(cs->data);
    cs->data = NULL;
    cs->capacity = 0;
}

//Добавление элемента в карте символов
Status add_cs(CharSet *cs, char c){
    if (cs == NULL || cs->data == NULL)
        return ERR_NULL;
    unsigned char uc = (unsigned char)c;
    if (uc >= cs->capacity)
        return ERR_INPUT;
    cs->data[uc] = true;
    return OK;
}

//Проверка, что элемент есть в карте символов
bool contain_cs(const CharSet *cs, char c){
    if (cs == NULL || cs->data == NULL)
        return false;
    unsigned char uc = (unsigned char)c;
    if (uc >= cs->capacity)
        return false;
    return cs->data[uc];
}

//Очистка всей памяти customSortString
void free_all(CharSet *cs1, CharSet *cs2, HashTable **ht){
    free_cs(cs1);
    free_cs(cs2);
    ht_free(ht);
}

//Функция сортирующая строку s в порядке order
char* customSortString(char* order, char* s) {
    //Инициализируем хеш-таблицу
    HashTable *ht = NULL;
    Status st = ht_init(&ht, MIN_HT_SIZE);
    if (st != OK)
        return NULL;

    //Инициализируем карту символов, которые входят в order
    CharSet cs_order;
    st = init_cs(&cs_order);
    if (st != OK){
        ht_free(&ht);
        return NULL;
    }

    //Инициализируем карту символов, которые входят в order
    CharSet cs_unique;
    st = init_cs(&cs_unique);
    if (st != OK){
        ht_free(&ht);
        free_cs(&cs_order);
        return NULL;
    }

    //Запоминаем символы из order в таблицу и в карту
    for (size_t i = 0; order[i] != '\0'; i++){
        //Добавляем символ в хеш-таблицу
        st = ht_insert(&ht, order[i], 0, true);
        if (st != OK){
            free_all(&cs_order, &cs_unique, &ht);
            return NULL;
        }
        //Добавляем символ в карту
        st = add_cs(&cs_order, order[i]);
        if (st != OK){
            free_all(&cs_order, &cs_unique, &ht);
            return NULL;
        }
    }

    //Проходим всю строку и запоминаем кол-во каждого символа в HashTable
    for (size_t i = 0; s[i] != '\0'; i++){
        //Увеличиваем счётчик кол-ва элементов с таким ключом
        st = ht_increment(&ht, s[i]);
        if (st != OK){
            free_all(&cs_order, &cs_unique, &ht);
            return NULL;
        }

        //Если элемент не в order, то добавляем к остальным символам
        if (!contain_cs(&cs_order, s[i])){
            st = add_cs(&cs_unique, s[i]);
            if (st != OK){
                free_all(&cs_order, &cs_unique, &ht);
                return NULL;
            }
        }
    }

    //Создаём новую строку длины s и записываем в неё отсортированную строку символов по order
    char *res = malloc((strlen(s) + 1) * sizeof(*res));
    if (res == NULL){
        free_all(&cs_order, &cs_unique, &ht);
        return NULL;
    }

    //Кол-во добавленных элементов в нашу строку
    size_t k = 0; 

    //Пробегаемся по order и добавляем соответствующее кол-во таргет символов на нужную позицию
    for (size_t i = 0; order[i] != '\0'; i++){
        //Находим кол-во данного символа
        int count = 0;
        st = ht_get_value(ht, order[i], &count);
        if (st != OK){
            free_all(&cs_order, &cs_unique, &ht);
            free(res);
            return NULL;
        }
        //Записываем данный символ count раз в строку
        for (size_t j = 0; j < count; j++)
            res[k++] = order[i]; 
    }

    //Добавляем оставшиеся символы, которые не входят в order
    for (size_t i = 0; i < cs_unique.capacity; i++){
        //Если нет символа, то скипаем
        if (!cs_unique.data[i])
            continue;

        //Находим кол-во данного символа
        int count = 0;
        st = ht_get_value(ht, i, &count);
        if (st != OK){
            free_all(&cs_order, &cs_unique, &ht);
            free(res);
            return NULL;
        }

        //Записываем данный символ count раз в строку
        for (size_t j = 0; j < count; j++)
            res[k++] = i; 
    }

    //Очищаем всю память и возвращаем результат
    free_all(&cs_order, &cs_unique, &ht);
    res[k] = '\0';
    return res;
}
