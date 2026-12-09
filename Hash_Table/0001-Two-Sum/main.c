#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

#define HASH_BASE 36
#define INITIAL_SIZE 1024

// ===== Прототипы структур (нужны до использования в прототипах функций) =====

//Структура для состояния ячейки
typedef enum{
    EMPTY = 0,
    FILLED = 1,
} ItemStatus;

//Структура для одного элемента hash таблицы
typedef struct{
    int value; //Значение элемента
    size_t idx; //Позиция его в исходном массиве
    ItemStatus occupied; //Статус ячейки
} IndexedValue;

//Структура для hash-таблицы для элементов массива, которые уже найдены меньшие target
typedef struct {
    IndexedValue *data; //Таблица, содержащая элементы массива, которые уже найденные меньше target, с их индексами
    size_t size; //Размер таблицы
    size_t count; //Кол-во элементов, которые добавлены в таблицу
} HashTable;

//Enum для возврата статуса функций
typedef enum {
    OK = 0,
    NO_MEMORY = 1,
} Status;

// ===== Прототипы функций (чтобы не было implicit declaration) =====
static size_t hash(long long int key, size_t size);
Status init_table(HashTable *table, size_t size);
void free_table(HashTable *table);
static Status put_no_rehash(IndexedValue item, HashTable *table);
Status rehash(HashTable *table);
ItemStatus get_item(long long int value, HashTable *table, IndexedValue *out);
Status put_item(IndexedValue item, HashTable *table);
int* twoSum(int* nums, int numsSize, int target, int* returnSize);

// ===== Простые числа для размера таблицы =====
// При открытой адресации размер таблицы должен быть простым числом,
// иначе hash % size даёт мало различных значений и провоцирует коллизии.
static const size_t PRIMES[] = {
    // --- малые ---
    17, 37, 79, 163, 331, 673, 1361, 2729, 5471, 10949,
    // --- средние ---
    21911, 43853, 87719, 175447, 350899, 701819, 1403641,
    2807303, 5614657, 11229331, 22458671, 44917381, 89834777,
    179669557, 359339171, 718678369, 1437356741,
    // --- большие (для массивов порядка 10^9) ---
    2147483647u,          // 2^31 - 1, простое
    4294967291u,          // наибольшее 32-битное простое
    8589934583ULL,        // > 2^33, простое
    17179869143ULL,       // > 2^34, простое
    34359738337ULL,       // > 2^35, простое
    68719476731ULL,       // > 2^36, простое
    137438953447ULL,      // > 2^37, простое
    274877906899ULL,      // > 2^38, простое
    549755813881ULL,      // > 2^39, простое
    1099511627689ULL,     // > 2^40, простое
    2199023255531ULL,     // > 2^41, простое
    4398046511093ULL,     // > 2^42, простое
    8796093022151ULL,     // > 2^43, простое
    17592186044399ULL,    // > 2^44, простое
    35184372088777ULL,    // > 2^45, простое
    70368744177643ULL,    // > 2^46, простое
    140737488355213ULL,   // > 2^47, простое
    281474976710597ULL,   // > 2^48, простое
    562949953421231ULL,   // > 2^49, простое
    1125899906842597ULL,  // > 2^50, простое
    2251799813685119ULL,  // > 2^51, простое
    4503599627370449ULL,  // > 2^52, простое
    9007199254740881ULL,  // > 2^53, простое
    18014398509481951ULL, // > 2^54, простое
    36028797018963913ULL, // > 2^55, простое
    72057594037927931ULL, // > 2^56, простое
    144115188075855859ULL,// > 2^57, простое
    288230376151711717ULL,// > 2^58, простое
    576460752303423433ULL,// > 2^59, простое
    1152921504606846883ULL, // > 2^60, простое
    2305843009213693951ULL, // > 2^61, простое
    4611686018427387847ULL, // > 2^62, простое
    9223372036854775783ULL, // наибольшее 64-битное простое (2^63 - 25)
};

#define PRIMES_COUNT (sizeof(PRIMES) / sizeof(PRIMES[0]))

// Возвращает наименьшее простое число из таблицы, не меньшее n
static size_t next_prime_ge(size_t n) {
    for (size_t i = 0; i < PRIMES_COUNT; i++)
        if (PRIMES[i] >= n)
            return PRIMES[i];
    return PRIMES[PRIMES_COUNT - 1];
}

//Function to calculate the hash value of a integer using the algorithm from Rabin-Carp
// size передаётся явно, чтобы hash не зависел от структуры HashTable (и не было циклической зависимости)
static size_t hash(long long int key, size_t size) {
    // Работаем с беззнаковым значением: llabs(LLONG_MIN) — UB, поэтому приводим вручную
    unsigned long long value = (key < 0) ? -(unsigned long long)key : (unsigned long long)key;
    size_t h = 0, q = 1;
    for (size_t i = 0; value > 0; i++, q *= HASH_BASE, value /= HASH_BASE)
        h += (size_t)((value % HASH_BASE)) * q;
    //Если число отрицательное, то делаем дополнительный сдвиг
    if (key < 0)
        h <<= 1;
    // Перемешивание (Knuth multiplicative hash), чтобы младшие биты не были коррелированы с value
    // и чтобы size-степень-двойки (если вдруг) не давала «схлопывания» в малое подмножество.
    h *= 2654435761u;
    return h % size;
}

//Функция для инициализации таблицы
Status init_table(HashTable *table, size_t size) {
    if (size == 0)
        size = INITIAL_SIZE;
    table->data = calloc(size, sizeof(*table->data));
    if (table->data == NULL) {
        table->size  = 0;
        table->count = 0;
        return NO_MEMORY;
    }
    table->size = size;
    table->count = 0;
    return OK;
}

//Освобождение памяти таблицы
void free_table(HashTable *table){
    free(table->data);
    table->data = NULL;
    table->size = 0;
    table->count = 0;
}

// Вставка БЕЗ вызова rehash — используется и при обычной вставке, и внутри rehash,
// чтобы не было бесконечной рекурсии rehash -> put_item -> rehash.
// Линейное пробирование: pos = (h + probe) % size, probe = 0..size-1.
static Status put_no_rehash(IndexedValue item, HashTable *table){
    if (table->size == 0) // таблица ещё не инициализирована
        return NO_MEMORY;
    size_t h = hash(item.value, table->size);
    for (size_t probe = 0; probe < table->size; probe++) {
        size_t pos = (h + probe) % table->size;
        if (table->data[pos].occupied == EMPTY) {
            // Нашли свободную ячейку — вставляем
            table->data[pos] = item;
            table->data[pos].occupied = FILLED;
            table->count++;
            return OK;
        }
        if (table->data[pos].value == item.value) {
            // Элемент с таким value уже есть. Для twoSum достаточно не дублировать;
            // idx не обновляем, чтобы не потерять более ранний индекс.
            return OK;
        }
    }
    // Таблица заполнена (не должно случаться при load < 0.7)
    return NO_MEMORY;
}

//Функция для увеличения hash-таблицы и размещение всех элементов по новому хешу
Status rehash(HashTable *table){
    //Сохраняем данные данной таблицы
    IndexedValue *old_data = table->data;
    size_t old_size = table->size;
    size_t new_size = next_prime_ge(table->size * 2); // простое число, а не степень двойки

    //Выделение памяти под новую таблицу (calloc — все occupied == EMPTY)
    IndexedValue *new_data = calloc(new_size, sizeof(*new_data));
    if (new_data == NULL)
        return NO_MEMORY; // старая таблица не тронута — можно продолжать работу

    //Изменяем новую таблицу
    table->data = new_data;
    table->size = new_size;
    table->count = 0;

    //Размещаем все элементы по хешу в этой новой таблице (put_no_rehash — без рекурсии)
    for (size_t i = 0; i < old_size; i++)
        if (old_data[i].occupied == FILLED) {
            Status st = put_no_rehash(old_data[i], table);
            if (st != OK) {
                // Теоретически невозможно при load < 0.7, но на всякий случай
                free(new_data);
                table->data  = old_data;
                table->size  = old_size;
                // count восстановить нельзя точно — пересчитаем
                table->count = 0;
                for (size_t j = 0; j < old_size; j++)
                    if (old_data[j].occupied == FILLED)
                        table->count++;
                return st;
            }
        }

    free(old_data); //Освобождаем память сохранённой таблицы
    return OK;
}

//Получение элемента из hash-Таблицы
ItemStatus get_item(long long int value, HashTable *table, IndexedValue *out){
    if (table->size == 0) // таблица ещё не инициализирована — считаем пустой
        return EMPTY;
    // value вне диапазона int не может лежать в таблице (там только int)
    if (value < INT32_MIN || value > INT32_MAX)
        return EMPTY;
    size_t h = hash(value, table->size);
    // Линейное пробирование: идём, пока не встретим EMPTY (элемента нет)
    // или пока не найдём совпадение по value (элемент есть).
    for (size_t probe = 0; probe < table->size; probe++) {
        size_t pos = (h + probe) % table->size;
        if (table->data[pos].occupied == EMPTY)
            return EMPTY; // встретили пустую — дальше элемента быть не может
        if (table->data[pos].value == (int)value) {
            *out = table->data[pos];
            return FILLED;
        }
    }
    return EMPTY; // прошли всю таблицу — не нашли
}

//Добавление элемента в hash-Таблицу
Status put_item(IndexedValue item, HashTable *table){
    // Триггер роста — load factor > 0.7 (а не коллизия, как было раньше).
    // Иначе rehash не лечит коллизии, а только гоняет размер.
    if (table->size == 0 || (table->count + 1) * 10 >= table->size * 7) {
        Status st = rehash(table);
        if (st != OK)
            return st;
    }
    return put_no_rehash(item, table);
}

//Функция для нахождения двух индексов чисел в массиве, которые нужно сложить, чтобы получить target
int* twoSum(int* nums, int numsSize, int target, int* returnSize) {
    *returnSize = 0;
    //Создаём хеш-таблицу для чисел и их индексов
    HashTable table;
    // Стартовый размер — с запасом, чтобы избежать частых rehash
    if (init_table(&table, next_prime_ge((size_t)numsSize * 2 + 1)) == NO_MEMORY)
        return NULL;

    int *ans = malloc(2 * sizeof(*ans)); //Массив для сохранения двух индексов, которые будут возвращены
    //Не получилось выделить память
    if (ans == NULL){
        free_table(&table);
        return NULL;
    }

    //Заполняем таблицу и параллельно пытаем собрать target из двух чисел
    for (int i = 0; i < numsSize; i++){
        IndexedValue curr_item; //Для хранения значения в ячейке с необходимым числом
        int first_number = nums[i]; //Первое число в сумме
        long long int second_number = (long long int)target - first_number; //Второе число (long long — чтобы не было переполнения int)
        //Проверяем, что уже было второе число среди чисел.
        // get_item сам выполнит пробирование — если в ячейке hash(second_number) лежит
        // другое число (коллизия), он пойдёт дальше и либо найдёт second_number, либо вернёт EMPTY.
        if (get_item(second_number, &table, &curr_item) == FILLED){
            //Если по данному хешу лежит искомое число, то мы нашли индексы двух искомых чисел
            if (second_number == curr_item.value){
                free_table(&table);
                ans[1] = i;
                ans[0] = (int)curr_item.idx;
                *returnSize = 2;
                return ans;
            }
        }

        //Если не нашлось подходящего второго числа для суммы, то добавляем это число в hash-таблицу
        IndexedValue item;
        item.idx = (size_t)i;
        item.occupied = FILLED;
        item.value = nums[i];
        //Не получилось добавить элемент из-за памяти
        if (put_item(item, &table) == NO_MEMORY){
            free_table(&table);
            free(ans);
            *returnSize = 0;
            return NULL;
        }
    }

    //Не нашли подходящие два числа
    free_table(&table);
    free(ans);
    *returnSize = 0;
    return NULL;
}


int main(void){
    int numsSize; //Кол-во чисел, подающихся на вход
    if (scanf("%d", &numsSize) != 1 || numsSize < 0){
        printf("bad input\n");
        return EXIT_FAILURE;
    }

    int *nums = malloc(numsSize * sizeof(*nums)); //Выделяем память под массив
    //Проверяем, что malloc смог выделить память
    if (nums == NULL){
        printf("malloc failed\n");
        return EXIT_FAILURE;
    }

    for (int i = 0; i < numsSize; i++)
        if (scanf("%d", &nums[i]) != 1){
            printf("bad input\n");
            free(nums);
            return EXIT_FAILURE;
        }

    int target; //Искомая сумма двух чисел
    if (scanf("%d", &target) != 1){
        printf("bad input\n");
        free(nums);
        return EXIT_FAILURE;
    }

    int returnSize; //Кол-во элементов в массиве, которые возвращены функцией

    //Находим индекс двух чисел, которые нужно сложить, чтобы получить target
    int *array = twoSum(nums, numsSize, target, &returnSize);

    //Очищаем память
    free(nums);

    //Вывод результата: двух индексов
    printf("result: ");
    for (int i = 0; i < returnSize; i++)
        printf(" %d", array[i]);
    printf("\n");

    free(array);

    return EXIT_SUCCESS;
}