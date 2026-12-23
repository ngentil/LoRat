// Made by receiver/tables.py. Don't edit.
#define MARK_LISTEN 11354
#define MARK_FIRST 13575
#define MARK_NEXT 12746
// The same with smaller scores, so they fit in a byte and more are added at once. Each mark is set so luck passes no more often.
#define MARK_LISTEN16 710
#define MARK_RECENT 379
#define MARK_FIRST2 6805
#define MARK_NEXT2 6390
#define MARK_EARLY 1365
#define MARK_SURE 2702
// [n]: what being the n-th loudest is worth. Past 128, nothing. SCORE16: divided by 16, for listening. SCORE2: by 2, for reading
static const uint8_t SCORE16[145] = {0, 30, 26, 23, 22, 20, 19, 18, 17, 17, 16, 15, 15, 14, 14, 13, 13, 13, 12, 12, 12, 11, 11, 11, 10, 10, 10, 10, 9, 9, 9, 9, 9, 8, 8, 8, 8, 8, 8, 7, 7, 7, 7, 7, 7, 7, 6, 6, 6, 6, 6, 6, 6, 6, 5, 5, 5, 5, 5, 5, 5, 5, 5, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint8_t SCORE2[145] = {0, 243, 208, 188, 173, 162, 153, 145, 139, 133, 127, 123, 118, 114, 111, 107, 104, 101, 98, 95, 93, 90, 88, 86, 84, 82, 80, 78, 76, 74, 73, 71, 69, 68, 66, 65, 63, 62, 61, 59, 58, 57, 56, 55, 53, 52, 51, 50, 49, 48, 47, 46, 45, 44, 43, 42, 41, 40, 40, 39, 38, 37, 36, 35, 35, 34, 33, 32, 32, 31, 30, 29, 29, 28, 27, 27, 26, 25, 25, 24, 24, 23, 22, 22, 21, 20, 20, 19, 19, 18, 18, 17, 17, 16, 15, 15, 14, 14, 13, 13, 12, 12, 11, 11, 10, 10, 9, 9, 8, 8, 8, 7, 7, 6, 6, 5, 5, 4, 4, 4, 3, 3, 2, 2, 2, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
