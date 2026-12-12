struct ListNode {
    int val;
    struct ListNode *next;
};

#include <stddef.h>

//Сливаем два подсписка длины width
static struct ListNode* merge(size_t width, struct ListNode *a, struct ListNode *b, struct ListNode **cur, struct ListNode **last) {
    struct ListNode dummy = {0, NULL}; //Фиктивный указатель для перевещивания нодов на него
    struct ListNode *tail = &dummy; //Указатель на конец слившегося списка
    size_t i = 0, j = 0; //Кол-во добавленных элементов из первого подсписка и второго

    //Сливаем два подсписка, добавляя наименьший элемент из них в tail
    while (i < width && j < width && a && b) {
        if (a->val <= b->val) { tail->next = a; a = a->next; i++; }
        else                  { tail->next = b; b = b->next; j++; }
        tail = tail->next;
    }

    //Докидываем остатки в tail из подсписков
    while (i < width && a) { tail->next = a; a = a->next; i++; tail = tail->next; }
    while (j < width && b) { tail->next = b; b = b->next; j++; tail = tail->next; }

    
    *cur = b; //Меняем cur на следующий подмассив
    *last = tail; //Отмечаем, что данный элемент последний
    tail->next = NULL; //Отмечаем, что конец подсписка
    return dummy.next;
}

//Сливаем все подсписки длиной width
static struct ListNode* merge_pass(struct ListNode *head, size_t width, size_t *merges) {
    struct ListNode dummy = {0, NULL};
    struct ListNode *tail = &dummy;
    struct ListNode *cur = head;

    while (cur) {
        //Находим указатели на левый и правый подсписок
        struct ListNode *left = cur, *left_tail = cur;
        for (size_t i = 0; i < width && cur; i++)
            cur = cur->next;
        struct ListNode *right = cur;
        
        //Сливаем два подсписка
        struct ListNode *last = NULL;
        struct ListNode *merged = merge(width, left, right, &cur, &last);

        //Добавляем слившийся подсписок в tail и перемещаем указатель на конец его, также сдвигаем cur до следующего подсписка длины width
        tail->next = merged;
        tail = last;

        //Подсчитываем каждую пару
        (*merges)++;
    }
    return dummy.next;
}

//MergeSort на списках
struct ListNode* sortList(struct ListNode *head) {
    if (!head || !head->next) return head;

    size_t merges = 2;  // заведомо > 1, чтобы войти в цикл
    for (size_t width = 1; merges > 1; width *= 2) {
        merges = 0;
        head = merge_pass(head, width, &merges);
    }

    return head;
}