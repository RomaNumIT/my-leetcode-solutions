#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#define RADIX_BASE 10 //Основание системы счисления (кол-во цифр в ней)
#define MIN_HT_SIZE 1024 //Минимальный размер создаваемой хеш-таблицы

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
    if (ht->slots[idx].key != key || ht->slots[idx].state != FULL){
        *out = 0;
        return ERR_NOT_EXIST;
    }

    //Если нашли:
    *out = ht->slots[idx].value;
    return OK;
}

// Проверяет, содержится ли ключ key в таблице ht.
Status ht_contains(const HashTable *ht, int key, bool *out){
    //Подан пустой указатель
    if (ht == NULL || out == NULL)
        return ERR_NULL;

    //Пробуем получить значение по ключу
    int value = 0;
    Status st = ht_get_value(ht, key, &value);

    //Ключ не найден — это не ошибка, а нормальный результат
    if (st == ERR_NOT_EXIST){
        *out = false;
        return OK;
    }

    //Прочие ошибки (ERR_NULL, ERR_INPUT и т.д.) — пробрасываем
    if (st != OK)
        return st;

    //Нашли ключ
    *out = true;
    return OK;
}

//Добавляет элемент в таблицу или увеличивает счётчик по данному элементу
Status ht_increment(HashTable **ht, int key) {
    if (ht == NULL || *ht == NULL)
        return ERR_NULL;

    //Проверка load factor до вставки нового ключа.
    Status st = ht_rehash_if_necessary(ht, true);
    if (st != OK)
        return st;

    //Определяем значение хеша данного ключа
    size_t cap = (*ht)->capacity;
    size_t idx = 0;
    st = ht_int_hash(key, cap, &idx);
    if (st != OK)
        return st;

    //Индексы для первой удалённой ячейки, текущего символа
    size_t first_deleted = SIZE_MAX;
    size_t curr = idx;

    //Один проход по кластеру
    while ((*ht)->slots[curr].state != EMPTY) {
        if ((*ht)->slots[curr].state == FULL && (*ht)->slots[curr].key == key) {
            //Ключ найден — увеличиваем счётчик.
            (*ht)->slots[curr].value++;
            return OK;
        }
        if (first_deleted == SIZE_MAX && (*ht)->slots[curr].state == DELETED)
            first_deleted = curr;
        curr = (curr + 1) % cap;
    }

    //Ключ не найден — вставляем в первый DELETED или в EMPTY.
    size_t target = (first_deleted != SIZE_MAX) ? first_deleted : curr;
    (*ht)->slots[target].state = FULL;
    (*ht)->slots[target].key   = key;
    (*ht)->slots[target].value = 1;
    (*ht)->count++;

    return OK;
}

//Функция для нахождения делителя, по которому можно получить при делении цифру на нужной позиции
size_t place_value(size_t place) {
    size_t value = 1;
    for (size_t i = 1; i < place; i++)
        value *= RADIX_BASE;
    return value;
}

//Структура-счётчик частот цифр разряда
typedef struct RadixCounter{
    size_t *counts; //Сколько элементов с цифрой
    size_t radix; //Основание: 10, 256 и т.д.
    size_t total; //Кол-во всех элементов
} RadixCounter;

//Инициализация структуры-счётчика
Status rc_init(RadixCounter *rc, size_t initial_radix){
    //Подан пустой указатель
    if (rc == NULL)
        return ERR_NULL;    
    //Пустой RadixCounter нельзя объявлять
    if (initial_radix == 0)
        return ERR_INPUT;

    //Зануляем поля для безопасности
    rc->counts = NULL;
    rc->radix = 0;
    rc->total = 0;

    //Выделяем память под массив счётчика
    size_t *counts = calloc(initial_radix, sizeof(*counts));
    if (counts == NULL)
        return ERR_MEM;

    //Обновляем поля
    rc->radix = initial_radix;
    rc->counts = counts;
    return OK;
}

//Очистка памяти структуры-счётчика
void rc_free(RadixCounter *rc){
    if (rc == NULL) 
        return;
    free(rc->counts);
    rc->counts = NULL;
    rc->radix = 0;
    rc->total = 0;
}

//Инкрементирование значения по цифре в структуре-счётчике
Status rc_increment(RadixCounter *rc, size_t digit){
    //Подан пустой указатель
    if (rc == NULL || rc->counts == NULL)
        return ERR_NULL;
    //Проверяем, что цифра допустима
    if (digit >= rc->radix)
        return ERR_INPUT;
    rc->counts[digit]++;
    rc->total++;
    return OK;
}

//Состовляем префиксные суммы
Status rc_prefix_sums(RadixCounter *rc){
    //Подан пустой указатель
    if (rc == NULL || rc->counts == NULL)
        return ERR_NULL;

    //Составляем префиксную сумму
    for (size_t i = 1; i < rc->radix; i++)
        rc->counts[i] += rc->counts[i - 1];
    return OK;
}

//Деклемируем значение по цифре, и возвращаем его
Status rc_decrement(RadixCounter *rc, size_t digit, size_t *out){
    //Подан пустой указатель
    if (rc == NULL || rc->counts == NULL || out == NULL)
        return ERR_NULL;
    //Цифра не из диапазона
    if (digit >= rc->radix)
        return ERR_INPUT;

    //Деклемируем значение по цифре, и возвращаем его
    *out = --rc->counts[digit];
    return OK;
}

//Обнуление счётчиков (для перехода к следующему разряду)
void rc_reset(RadixCounter *rc){
    if (rc == NULL || rc->counts == NULL)
        return ;
    memset(rc->counts, 0, rc->radix * sizeof(*rc->counts));
    rc->total = 0;
}

//Структура для буфера чисел
typedef struct {
    int   *data;
    size_t length;
} ScratchBuffer;

//Инициализация буфера
Status sb_init(ScratchBuffer *sb, size_t initial_length){
    //Подан пустой указатель
    if (sb == NULL)
        return ERR_NULL;
    //Проверяем размер, что размер допустим
    if (initial_length == 0)
        return ERR_INPUT;
    
    //Выделяем память под буфер
    int *data = calloc(initial_length, sizeof(*data));
    if (data == NULL)
        return ERR_MEM;
    
    //Обновляем поля
    sb->data = data;
    sb->length = initial_length;
    return OK;
}

//Копирование массива в буфер
Status sb_copy_in(ScratchBuffer *sb, const int *arr, size_t len){
    //Подан пустой указатель
    if (sb == NULL || sb->data == NULL || arr == NULL)
        return ERR_NULL;
    //Подан неверный массив или буфер (разные размеры)
    if (sb->length != len)
        return ERR_INPUT;
    
    //Копируем все элементы из arr в sb
    memcpy(sb->data, arr, len * sizeof(*arr));
    return OK;
}

//Копирование из буфера в массив
Status sb_copy_out(ScratchBuffer *sb, int *arr, size_t len){
    //Подан пустой указатель
    if (sb == NULL || sb->data == NULL || arr == NULL)
        return ERR_NULL;
    //Подан неверный массив или буфер (разные размеры)
    if (sb->length != len)
        return ERR_INPUT;
    
    //Копируем все элементы из arr в sb
    memcpy(arr, sb->data, len * sizeof(*arr));
    return OK;
}

//Положить элемент по индексу в буффер
Status sb_put(ScratchBuffer *sb, int value, size_t idx){
    //Подан пустой указатель
    if (sb == NULL || sb->data == NULL)
        return ERR_NULL;
    //Указатель не валидный
    if (idx >= sb->length)
        return ERR_INPUT;
    
    //Обновляем значение по индексу
    sb->data[idx] = value;
    return OK;
}

//Заполнения буффера в отсортированном порядке на основании префиксных сумм
Status sb_fill_by_prefix(ScratchBuffer *sb, const int *arr, size_t len, size_t place, RadixCounter *rc){
    //Подан пустой указатель
    if (arr == NULL || rc == NULL || rc->counts == NULL || sb == NULL || sb->data == NULL)
        return ERR_NULL;
    //Подан неправильного размера буфера
    if (sb->length != len)
        return ERR_INPUT;

    //Находим делитель для получения нужной цифры
    size_t divisor = place_value(place);

    //Заполняем буфер числами в нужном порядке
    for (size_t i = len; i-- > 0;){
        size_t digit = (arr[i] / divisor) % rc->radix, idx = 0;
        //Находим позицию в буфере для данной цифры
        Status st = rc_decrement(rc, digit, &idx);
        if (st != OK)
            return st;
        //Устанавливаем число в правильную позицию
        st = sb_put(sb, arr[i], idx);
        if (st != OK)
            return st;
    }

    return OK;
}

//Изменяет длину буфера на new_length.
Status sb_resize(ScratchBuffer *sb, size_t new_length){
    //Подан пустой указатель
    if (sb == NULL)
        return ERR_NULL;

    //Размер не меняется — ничего не делаем
    if (new_length == sb->length)
        return OK;

    //Особый случай: new_length == 0 — освобождаем данные
    if (new_length == 0){
        free(sb->data);
        sb->data = NULL;
        sb->length = 0;
        return OK;
    }

    //Проверяем, что новый размер допустим (переполнение size_t)
    if (new_length > SIZE_MAX / sizeof(*sb->data))
        return ERR_OVERFLOW;

    //Запоминаем старую длину для зануления новых ячеек
    size_t old_length = sb->length;

    //Перевыделяем память. ВАЖНО: результат в отдельную переменную,
    //чтобы при ошибке не потерять старый указатель.
    int *new_data = realloc(sb->data, new_length * sizeof(*new_data));
    if (new_data == NULL)
        return ERR_MEM;   // старый sb->data и sb->length не тронуты

    //Обновляем поля
    sb->data = new_data;
    sb->length = new_length;

    //Зануляем новые ячейки (если буфер вырос)
    if (new_length > old_length)
        memset(sb->data + old_length, 0, (new_length - old_length) * sizeof(*sb->data));

    return OK;
}

//Очистка памяти буфера
void sb_free(ScratchBuffer *sb){
    //Подан пустой указатель
    if (sb == NULL)
        return;
    free(sb->data);
    sb->data = NULL;
    sb->length = 0;
}

//Функция для подсчёта кол-ва чисел, у которых на позиции place стоит определённая цифра из основания RADIX_BASE
Status count_digit_frequencies(const int *arr, size_t len, size_t place, RadixCounter *rc){
    //Подан пустой указатель
    if (arr == NULL || rc == NULL || rc->counts == NULL)
        return ERR_NULL;

    //Находим делитель для получения нужной цифры
    size_t divisor = place_value(place);

    //Считаем кол-во чисел с определённой цифрой на позиции place
    for (size_t i = 0; i < len; i++){
        size_t digit = (arr[i] / divisor) % rc->radix;
        Status st = rc_increment(rc, digit);
        if (st != OK)
            return st;
    }
    
    return OK;
}

//Сортировка подсчётом (для цифр основания radix_base). place - по какому разряду сортировать
Status counting_sort(int *arr, size_t len, size_t place, RadixCounter *rc, ScratchBuffer *sb){
    //Подан пустой указатель
    if (arr == NULL || rc == NULL || rc->counts == NULL || sb == NULL || sb->data == NULL)
        return ERR_NULL;
    //Подан неправильного размера буфера
    if (sb->length != len)
        return ERR_INPUT;

    //Обнуляем счётчик
    rc_reset(rc);
    
    //Считаем кол-во чисел с определённой цифрой на позиции place
    Status st = count_digit_frequencies(arr, len, place, rc);
    if (st != OK)
        return st;

    //Составляем префиксную сумму
    st = rc_prefix_sums(rc);
    if (st != OK)
        return st;
    
    //Заполняем буфер числами в нужном порядке
    st = sb_fill_by_prefix(sb, arr, len, place, rc);
    if (st != OK)
        return st;
    
    //Обновляем основной массив
    st = sb_copy_out(sb, arr, len);
    if (st != OK)
        return st;
    return OK;
}

//Удаляем дубликаты, сохраняем в хеш-таблице кол-во вхождений каждого числа, подменяет массив arr на массив уникальных элементов и кол-во уникальных элементов
Status extract_unique(int *arr, size_t len, ScratchBuffer *sb, size_t *unique_len, HashTable **ht){
    size_t j = 0; //Кол-во добавленных уникальных чисел
    //Проходимся по всему массиву
    for (size_t i = 0; i < len; i++){
        //Проверяем, содержиться ли число в таблице
        bool found = false;
        Status st = ht_contains(*ht, arr[i], &found);
        if (st != OK)
            return st;
        //Если не содержиться, то добавляем в буфер
        if (!found){
            st = sb_put(sb, arr[i], j++);
            if (st != OK)
                return st;
        }
        //Увеличиваем счётчик
        st = ht_increment(ht, arr[i]);
        if (st != OK)
            return st;
    }

    //Перебрасываем из буфера в arr
    Status st = sb_copy_out(sb, arr, len);
    if (st != OK)
        return st;
    *unique_len = j;
    return OK;
}

//Очистка всех выделенных данных в radix_sort
void radix_cleanup(RadixCounter *rc, ScratchBuffer *sb, HashTable **ht){
    rc_free(rc);
    sb_free(sb);
    ht_free(ht);
}

//Функция для нахождения максимального кол-во разрядов у числа в массиве
size_t max_digits(const int *arr, size_t len){
    if (arr == NULL || len == 0)
        return 0;
    int max_value = abs(arr[0]);
    for (size_t i = 1; i < len; i++)
        if (abs(arr[i]) > max_value)
            max_value = abs(arr[i]);
    size_t count = 1;
    while (max_value >= RADIX_BASE){
        max_value /= RADIX_BASE;
        count++;
    }
    return count;
}

//Разделение на положительные и отрицательные числа
Status split_by_sign(const int *arr, size_t len,
                     int **neg, size_t *neg_len,
                     int **pos, size_t *pos_len){
    if (arr == NULL || neg == NULL || neg_len == NULL || pos == NULL || pos_len == NULL)
        return ERR_NULL;

    // Считаем, сколько отрицательных и неотрицательных
    size_t n_neg = 0, n_pos = 0;
    for (size_t i = 0; i < len; i++){
        if (arr[i] < 0) n_neg++;
        else            n_pos++;
    }

    // Выделяем массивы (для пустых — NULL, чтобы не звать malloc(0))
    int *neg_arr = (n_neg > 0) ? malloc(n_neg * sizeof(*neg_arr)) : NULL;
    int *pos_arr = (n_pos > 0) ? malloc(n_pos * sizeof(*pos_arr)) : NULL;
    if ((n_neg > 0 && neg_arr == NULL) || (n_pos > 0 && pos_arr == NULL)){
        free(neg_arr);
        free(pos_arr);
        return ERR_MEM;
    }

    // Заполняем
    size_t i_neg = 0, i_pos = 0;
    for (size_t i = 0; i < len; i++){
        if (arr[i] < 0) neg_arr[i_neg++] = arr[i];
        else            pos_arr[i_pos++] = arr[i];
    }

    *neg = neg_arr; *neg_len = n_neg;
    *pos = pos_arr; *pos_len = n_pos;
    return OK;
}

//Подразрядна сортировка только для положительных чисел на основе counting_sort с предварительным хешированием дубликатов
Status radix_sort_pos(int *arr, size_t len){
    //Подан пустой указатель
    if (arr == NULL)
        return ERR_NULL;

    //Находим максимальное число разрядов, если их нет, то можно сразу выходить
    size_t passes = max_digits(arr, len);
    if (passes == 0)
        return OK;

    //Инициализируем счётчик
    RadixCounter rc;
    Status st = rc_init(&rc, RADIX_BASE);
    if (st != OK)
        return st;

    //Инициализируем буфер для сохранения уникальных элементов
    ScratchBuffer sb;
    st = sb_init(&sb, len);
    if (st != OK){
        rc_free(&rc);
        return st;
    }

    //Инициализруем хеш-таблицу для сохранения частоты
    HashTable *ht = NULL;
    st = ht_init(&ht, MIN_HT_SIZE);
    if (st != OK){
        rc_free(&rc);
        sb_free(&sb);
        return st;
    }

    //Удаляем дубликаты
    size_t unique_len = 0;
    st = extract_unique(arr, len, &sb, &unique_len, &ht);
    if (st != OK){
        radix_cleanup(&rc, &sb, &ht);
        return st;
    }

    //Изменяем размер буфера до кол-во уникальных чисел
    st = sb_resize(&sb, unique_len);
    if (st != OK){
        radix_cleanup(&rc, &sb, &ht);
        return st;
    }

    //Сортируем каждый разряд у всех чисел от самого младшего до самого старшего
    for (size_t i = 0; i < passes; i++){
        st = counting_sort(arr, unique_len, i + 1, &rc, &sb);
        if (st != OK){
            radix_cleanup(&rc, &sb, &ht);
            return st;
        }
    }

    //Расширяем буффер до базового размера
    st = sb_resize(&sb, len);
    if (st != OK){
        radix_cleanup(&rc, &sb, &ht);
        return st;
    }

    //Перекладываем туда числа с учётом их кратности
    size_t curr = 0; //Индекс текущей позиции для добавления в буфер
    for (size_t i = 0; i < unique_len; i++){
        //Находим кратность числа
        int count = 0;
        st = ht_get_value(ht, arr[i], &count);
        if (st != OK){
            radix_cleanup(&rc, &sb, &ht);
            return st;
        }

        //Закладываем в буффер число с учётом кратности
        for (size_t j = 0; j < count; j++){
            st = sb_put(&sb, arr[i], curr++);
            if (st != OK){
                radix_cleanup(&rc, &sb, &ht);
                return st;
            }
        }
    }

    //Пробрасываем буффер назад в arr
    st = sb_copy_out(&sb, arr, len);
    if (st != OK){
        radix_cleanup(&rc, &sb, &ht);
        return OK;
    }

    //Чистим память
    radix_cleanup(&rc, &sb, &ht);

    //Успешно заканчиваем
    return OK;
}

//Подразрядна сортировка на основе counting_sort с предварительным хешированием дубликатов
Status radix_sort(int *arr, size_t len){
    //Подан не валидный указатель
    if (arr == NULL) 
        return ERR_NULL;
    if (len == 0)    
        return OK;

    //Разделяем на отрицательные и неотрицательные
    int *neg = NULL, *pos = NULL;
    size_t neg_len = 0, pos_len = 0;
    Status st = split_by_sign(arr, len, &neg, &neg_len, &pos, &pos_len);
    if (st != OK) 
        return st;

    //Сортируем неотрицательную часть
    if (pos_len > 0){
        st = radix_sort_pos(pos, pos_len);
        if (st != OK){ free(neg); free(pos); return st; }
    }

    //Сортируем отрицательные числа по модулю
    if (neg_len > 0){
        //Проверить INT_MIN — он не представим в -x
        size_t int_min_count = 0;
        for (size_t i = 0; i < neg_len; i++)
            if (neg[i] == INT_MIN) 
                int_min_count++;

        //Создаём массив модулей для neg[i] != INT_MIN
        size_t abs_len = neg_len - int_min_count;
        int *neg_abs = (abs_len > 0) ? malloc(abs_len * sizeof(*neg_abs)) : NULL;
        if (abs_len > 0 && neg_abs == NULL){
             free(neg); 
             free(pos); 
             return ERR_MEM;
        }

        //Заполняем массив модулей
        size_t k = 0;
        for (size_t i = 0; i < neg_len; i++)
            if (neg[i] != INT_MIN)
                neg_abs[k++] = -neg[i];

        //Сортируем его по модулю
        if (abs_len > 0){
            st = radix_sort_pos(neg_abs, abs_len);
            if (st != OK){ free(neg_abs); free(neg); free(pos); return st; }
        }

        //Reverse модулей — теперь по убыванию модуля
        for (size_t i = 0; i < abs_len / 2; i++){
            int tmp = neg_abs[i];
            neg_abs[i] = neg_abs[abs_len - 1 - i];
            neg_abs[abs_len - 1 - i] = tmp;
        }

        //Вернуть в neg: INT_MIN-ы сначала, потом neg_abs с обратным знаком
        size_t idx = 0;
        for (size_t i = 0; i < int_min_count; i++)
            neg[idx++] = INT_MIN;
        for (size_t i = 0; i < abs_len; i++)
            neg[idx++] = -neg_abs[i];

        free(neg_abs);
    }

    //Склеиваем neg и pos
    for (size_t i = 0; i < neg_len; i++) arr[i] = neg[i];
    for (size_t i = 0; i < pos_len; i++) arr[neg_len + i] = pos[i];

    //Очищаем память
    free(neg);
    free(pos);
    return OK;
}

//Для leetcode:
int* sortArray(int* nums, int numsSize, int* returnSize) {
    //Подан пустой указатель
    if (nums == NULL || returnSize == NULL){
        *returnSize = 0;
        return NULL;
    }

    //Сортируем массив
    Status st = radix_sort(nums, numsSize);
    //Если произошла ошибка
    if (st != OK){
        *returnSize = 0;
        return NULL;
    }

    //Если всё отсортировалось, то возвращаем его
    *returnSize = numsSize;
    return nums;
}


//Проверка работы radix sort
int main(void){
    //Получаем кол-во чисел в массиве
    size_t len;
    if (scanf("%zu", &len) != 1){
        printf("bad input\n");
        return EXIT_FAILURE;
    }

    //Выделяем память под массив
    int *arr = malloc(len * sizeof(*arr));
    if (arr == NULL){
        printf("error memory\n");
        return EXIT_FAILURE;
    }

    //Заполняем массив с stdin
    for (size_t i = 0; i < len; i++)
        if (scanf("%d", &arr[i]) != 1){
            printf("bad input\n");
            free(arr);
            return EXIT_FAILURE;
        }
    
    //Сортируем массив с помощью сортировки radix_sort
    Status st = radix_sort(arr, len);
    if (st != OK){
        printf("sort failed\n");
        free(arr);
        return EXIT_FAILURE;
    }

    //Выводим результат в stdout
    printf("%d", arr[0]);
    for (size_t i = 1; i < len; i++)
        printf(" %d", arr[i]);
    printf("\n");

    //Очистка памяти
    free(arr);
    return EXIT_SUCCESS;
}