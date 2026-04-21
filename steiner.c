#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <math.h>
#include <time.h>
#include <windows.h>

// ------------------------------------------------------------
// Структуры данных
// ------------------------------------------------------------

// Точка (терминал или точка Штейнера)
typedef struct {
    int id;             // идентификатор
    char name[32];      // имя точки (только для терминалов)
    int x, y;           // координаты
    char type;          // тип 't' или 's'
    int *edges;         // динамический массив рёбер
    int edge_count;     // количество рёбер
    int edge_capacity;  // максимальное количество рёбер (выделенное количество)
} Point;

// Ребро
typedef struct {
    int id;             // идентификатор
    int v1, v2;         // ID точек, которые соединяет ребро
    int length;         // длина (манхэттенская)
} Edge;

// Граф
typedef struct {
    Point *points;      // динамический массив точек
    int point_count;    // количество точек
    int point_capacity; // максимальное количество точек (выделенное количество)
    Edge *edges;        // динамический массив рёбер
    int edge_count;     // количество рёбер
    int edge_capacity;  // максимальное количество рёбер (выделенное количество)
    int **dist_cache;   // матрица расстояний графа
    int cache_size;     // размер матрицы
    int cache_valid;    // валидность матрицы
} Graph;


// ------------------------------------------------------------
// Функции для работы с динамическими массивами
// ------------------------------------------------------------

// Инициализация графа
void init_graph(Graph *g) 
{
    g->point_capacity = 8;
    g->points = (Point*)malloc(g->point_capacity * sizeof(Point));
    g->point_count = 0;
    g->edge_capacity = 8;
    g->edges = (Edge*)malloc(g->edge_capacity * sizeof(Edge));
    g->edge_count = 0;
    g->dist_cache = NULL;
    g->cache_size = 0;
    g->cache_valid = 0;
}

// Добавление точки в граф
void add_point(Graph *g, Point p) 
{
    if (g->point_count >= g->point_capacity) 
    {
        g->point_capacity *= 2;
        g->points = (Point*)realloc(g->points, g->point_capacity * sizeof(Point));
    }
    g->points[g->point_count++] = p;
    g->cache_valid = 0;
}

// Добавление ребра в граф
void add_edge(Graph *g, Edge e) 
{
    if (g->edge_count >= g->edge_capacity) 
    {
        g->edge_capacity *= 2;
        g->edges = (Edge*)realloc(g->edges, g->edge_capacity * sizeof(Edge));
    }
    g->edges[g->edge_count++] = e;
}

// Освобождение памяти  матрицы расстояний
void free_dist_cache(Graph *g) 
{
    if (g->dist_cache) 
    {
        for (int i = 0; i < g->cache_size; i++)
        {
            free(g->dist_cache[i]);
        }
        free(g->dist_cache);
        g->dist_cache = NULL;
        g->cache_size = 0;
    }
    g->cache_valid = 0;
}
// Обновление матрицы расстояний
void rebuild_dist_cache(Graph *g) 
{
    free_dist_cache(g);
    int n = g->point_count;
    if (n == 0) return;
    g->dist_cache = (int**)malloc(n * sizeof(int*));
    for (int i = 0; i < n; i++) 
    {
        g->dist_cache[i] = (int*)malloc(n * sizeof(int));
        for (int j = 0; j < n; j++) 
        {
            g->dist_cache[i][j] = abs(g->points[i].x - g->points[j].x) +
                                  abs(g->points[i].y - g->points[j].y);
        }
    }
    g->cache_size = n;
    g->cache_valid = 1;
}

// Освобождение памяти
void free_graph(Graph *g) 
{
    for (int i = 0; i < g->point_count; i++) 
    {
        free(g->points[i].edges);
    }
    free(g->points);
    free(g->edges);
    free_dist_cache(g);
}

// ------------------------------------------------------------
// Функции для работы с точками
// ------------------------------------------------------------

// Рассчёт манхэттенского расстояния
int manhattan(int x1, int y1, int x2, int y2) 
{
    return abs(x1 - x2) + abs(y1 - y2);
}

// Поиск индекса точки i в массиве по ID
int find_point_index(Graph *g, int id) 
{
    for (int i = 0; i < g->point_count; i++) 
    {
        if (g->points[i].id == id) return i;
    }
    return -1;
}

// Добавление ребра в список связанных рёбер для точки
void add_edge_to_point(Point *p, int edge_id)
 {
    if (p->edge_count >= p->edge_capacity) 
    {
        p->edge_capacity = (p->edge_capacity == 0) ? 8 : p->edge_capacity * 2;
        p->edges = (int*)realloc(p->edges, p->edge_capacity * sizeof(int));
    }
    p->edges[p->edge_count++] = edge_id;
}

// ------------------------------------------------------------
// Построение MST для заданного набора точек, возвращает массив рёбер и их количество
// ------------------------------------------------------------
Edge* build_mst(Graph *g, int *mst_edge_count) 
{
    if (!g->cache_valid) rebuild_dist_cache(g);
    int n = g->point_count;
    if (n <= 1) 
    {
        *mst_edge_count = 0;
        return NULL;
    }

    // Массив флагов, означающих, что вершина уже добавлена в дерево
    int *visited = (int*)calloc(n, sizeof(int));
    // Массив для хранения минимального расстояния до дерева от каждой точки
    int *min_dist = (int*)malloc(n * sizeof(int));
    // Массив для хранения индекса родительской точки
    int *parent = (int*)malloc(n * sizeof(int));

    for (int i = 0; i < n; i++) 
    {
        min_dist[i] = INT_MAX;
        parent[i] = -1;
    }

    // Начинаем с точки с индексов 0
    min_dist[0] = 0;
    int edges_found = 0;
    Edge *mst_edges = (Edge*)malloc((n - 1) * sizeof(Edge));

    for (int step = 0; step < n; step++) 
    {
        // Находим первую (по индексу) непосещённую точку u с минимальным min_dist
        int u = -1;
        int best = INT_MAX;
        for (int i = 0; i < n; i++) 
        {
            if (!visited[i] && min_dist[i] < best) 
            {
                best = min_dist[i];
                u = i;
            }
        }
        if (u == -1) break;
        visited[u] = 1;

        // Если у точки u есть родитель, добавляем ребро
        if (parent[u] != -1) 
        {
            Edge e;
            e.id = -1;
            e.v1 = g->points[parent[u]].id;
            e.v2 = g->points[u].id;
            e.length = g->dist_cache[parent[u]][u];
            mst_edges[edges_found++] = e;
        }

        // Обновляем min_dist для соседей точки u
        for (int v = 0; v < n; v++) 
        {
            if (!visited[v]) 
            {
                int dist = g->dist_cache[u][v];
                if (dist < min_dist[v]) 
                {
                    min_dist[v] = dist;
                    parent[v] = u;
                }
            }
        }
    }

    *mst_edge_count = edges_found;
    free(visited);
    free(min_dist);
    free(parent);
    return mst_edges;
}

// Вычислить общую длину MST по массиву рёбер
int total_mst_length(Edge *edges, int count) 
{
    int sum = 0;
    for (int i = 0; i < count; i++) 
    {
        sum += edges[i].length;
    }
    return sum;
}

// ------------------------------------------------------------
// Вычисление выигрыша от добавления точки-кандидата
// ------------------------------------------------------------
int delta_mst(Graph *g, int x, int y) 
{
    // Сохраняем текущее состояние точек
    int old_count = g->point_count;
    // Добавляем точку-кандидат
    Point temp_point;
    temp_point.id = -1;
    temp_point.x = x;
    temp_point.y = y;
    temp_point.type = 's';
    temp_point.edges = NULL;
    temp_point.edge_count = 0;
    temp_point.edge_capacity = 0;
    strcpy(temp_point.name, "");

    // Добавляем точку в граф
    add_point(g, temp_point);
    int new_count = g->point_count;

    // Строим MST на новом множестве точек
    int new_mst_edge_count;
    Edge *new_mst = build_mst(g, &new_mst_edge_count);
    int new_len = total_mst_length(new_mst, new_mst_edge_count);

    // Убираем временную точку
    free(new_mst);
    g->point_count = old_count;

    // Теперь строим MST без этой точки
    int old_mst_edge_count;
    Edge *old_mst = build_mst(g, &old_mst_edge_count);
    int old_len = total_mst_length(old_mst, old_mst_edge_count);
    free(old_mst);

    return old_len - new_len;
}

// ------------------------------------------------------------
// Генерация сетки Ханана, возвращает массив пар (x,y) и их количество
// ------------------------------------------------------------
void generate_hanan_grid(Graph *g, int **xs, int **ys, int *num_x, int *num_y) 
{
    // Собираем уникальные x и y координаты из всех точек
    int *x_coords = (int*)malloc(g->point_count * sizeof(int));
    int *y_coords = (int*)malloc(g->point_count * sizeof(int));
    int x_count = 0, y_count = 0;

    for (int i = 0; i < g->point_count; i++) 
    {
        int found = 0;
        for (int j = 0; j < x_count; j++)
        {
            if (x_coords[j] == g->points[i].x) { found = 1; break; }
        }
        if (!found) x_coords[x_count++] = g->points[i].x;

        found = 0;
        for (int j = 0; j < y_count; j++) 
        {
            if (y_coords[j] == g->points[i].y) { found = 1; break; }
        }
        if (!found) y_coords[y_count++] = g->points[i].y;
    }

    // Сортируем координаты всех найденных точек
    for (int i = 1; i < x_count; i++) 
    {
        int key = x_coords[i];
        int j = i-1;
        while (j >= 0 && x_coords[j] > key) 
        {
            x_coords[j+1] = x_coords[j];
            j--;
        }
        x_coords[j+1] = key;
    }
    for (int i = 1; i < y_count; i++) 
    {
        int key = y_coords[i];
        int j = i-1;
        while (j >= 0 && y_coords[j] > key) 
        {
            y_coords[j+1] = y_coords[j];
            j--;
        }
        y_coords[j+1] = key;
    }

    *xs = x_coords;
    *ys = y_coords;
    *num_x = x_count;
    *num_y = y_count;
}

// ------------------------------------------------------------
// Удаление точек Штейнера, у которых степень ≤ 2
// ------------------------------------------------------------
void remove_low_degree_steiner(Graph *g) 
{
    // Обнуляем список связности для всех точек
    for (int i = 0; i < g->point_count; i++) 
    {
        g->points[i].edge_count = 0;
    }
    // Заполняем связность на основе текущих рёбер
    for (int i = 0; i < g->edge_count; i++) 
    {
        Edge e = g->edges[i];
        int idx1 = find_point_index(g, e.v1);
        int idx2 = find_point_index(g, e.v2);
        if (idx1 != -1 && idx2 != -1) 
        {
            add_edge_to_point(&g->points[idx1], e.id);
            add_edge_to_point(&g->points[idx2], e.id);
        }
    }

    // Удаляем точки Штейнера со степенью ≤ 2
    int removed = 1;
    while (removed) 
    {
        removed = 0;
        for (int i = 0; i < g->point_count; i++) 
        {
            if (g->points[i].type == 's' && g->points[i].edge_count <= 2) 
            {
                removed = 1;
                break;
            }
        }
        if (removed) 
        {
            // Полное перестроение графа без убранных точек
            Point *new_points = (Point*)malloc(g->point_capacity * sizeof(Point));
            int new_count = 0;
            for (int i = 0; i < g->point_count; i++) 
            {
                if (g->points[i].type == 's' && g->points[i].edge_count <= 2) 
                {
                    continue;
                }
                new_points[new_count++] = g->points[i];
            }
            // Пересоздаём MST для нового набора точек
            Graph temp_graph;
            init_graph(&temp_graph);
            for (int i = 0; i < new_count; i++) 
            {
                add_point(&temp_graph, new_points[i]);
            }
            // Строим MST для temp_graph
            int mst_edge_count;
            Edge *mst_edges = build_mst(&temp_graph, &mst_edge_count);
            // Обновляем глобальный граф
            free_graph(g);
            init_graph(g);
            for (int i = 0; i < new_count; i++) 
            {
                add_point(g, new_points[i]);
            }
            // Добавляем рёбра из MST
            for (int i = 0; i < mst_edge_count; i++) 
            {
                Edge e = mst_edges[i];
                e.id = g->edge_count + 1;
                add_edge(g, e);
            }
            free(mst_edges);
            free(new_points);
            break;
        }
    }
    g->cache_valid = 0;
}

// ------------------------------------------------------------
// Основной алгоритм I1S
// ------------------------------------------------------------
void i1s_algorithm(Graph *g)
 {
    int iteration = 0;
    int improved = 1;
    while (improved) 
    {
        improved = 0;
        // Генерируем сетку Ханана
        int *xs, *ys;
        int num_x, num_y;
        generate_hanan_grid(g, &xs, &ys, &num_x, &num_y);

        int best_x = 0, best_y = 0;
        int best_delta = 0;
        // Перебираем все узлы сетки
        for (int i = 0; i < num_x; i++) 
        {
            for (int j = 0; j < num_y; j++) 
            {
                int cx = xs[i];
                int cy = ys[j];
                // Пропускаем, если точка уже существует
                int exists = 0;
                for (int k = 0; k < g->point_count; k++) 
                {
                    if (g->points[k].x == cx && g->points[k].y == cy) 
                    {
                        exists = 1;
                        break;
                    }
                }
                if (exists) continue;
                int delta = delta_mst(g, cx, cy);
                if (delta > best_delta) 
                {
                    best_delta = delta;
                    best_x = cx;
                    best_y = cy;
                }
            }
        }
        free(xs);
        free(ys);

        if (best_delta > 0) 
        {
            improved = 1;
            // Добавляем точку Штейнера (c большим ID)
            Point new_point;
            new_point.id = g->point_count + 1000;
            new_point.x = best_x;
            new_point.y = best_y;
            new_point.type = 's';
            new_point.edges = NULL;
            new_point.edge_count = 0;
            new_point.edge_capacity = 0;
            strcpy(new_point.name, "");
            add_point(g, new_point);

            // Перестраиваем MST для нового множества точек
            int mst_edge_count;
            Edge *mst_edges = build_mst(g, &mst_edge_count);
            // Обновляем рёбра в графе
            g->edge_count = 0;
            for (int i = 0; i < mst_edge_count; i++) 
            {
                Edge e = mst_edges[i];
                e.id = g->edge_count + 1;
                add_edge(g, e);
            }
            free(mst_edges);

            // Удаляем точки Штейнера со степенью ≤ 2
            remove_low_degree_steiner(g);
        }
        iteration++;
        if (iteration > 100) break;
    }
}

// ------------------------------------------------------------
// Модифицированный алгоритм I1S
// ------------------------------------------------------------
void i1s_algorithm_modified(Graph *g)
{
    int iteration = 0;
    int improved = 1;
    while (improved) 
    {
        improved = 0;
        // Генерируем сетку Ханана
        int *xs, *ys;
        int num_x, num_y;
        generate_hanan_grid(g, &xs, &ys, &num_x, &num_y);
        
        // Один раз строим MST для текущего графа
        int old_mst_edge_count;
        Edge *old_mst = build_mst(g, &old_mst_edge_count);
        int old_len = total_mst_length(old_mst, old_mst_edge_count);
        free(old_mst);
        
        int best_x = 0, best_y = 0;
        int best_delta = 0;
        // Перебираем все узлы сетки
        for (int i = 0; i < num_x; i++) 
        {
            for (int j = 0; j < num_y; j++) 
            {
                int cx = xs[i], cy = ys[j];
                // Пропускаем, если точка уже существует
                int exists = 0;
                for (int k = 0; k < g->point_count; k++) 
                {
                    if (g->points[k].x == cx && g->points[k].y == cy) 
                    {
                        exists = 1; break;
                    }
                }
                if (exists) continue;
                Point temp;
                temp.id = -1; temp.x = cx; temp.y = cy; temp.type = 's';
                temp.edges = NULL; temp.edge_count = 0; temp.edge_capacity = 0;
                strcpy(temp.name, "");
                add_point(g, temp);
                // строим MST с новой точкой
                int new_mst_edge_count;
                Edge *new_mst = build_mst(g, &new_mst_edge_count);
                int new_len = total_mst_length(new_mst, new_mst_edge_count);
                free(new_mst);
                g->point_count--;
                g->cache_valid = 0;
                int delta = old_len - new_len;
                if (delta > best_delta) 
                {
                    best_delta = delta;
                    best_x = cx;
                    best_y = cy;
                }
            }
        }
        free(xs); free(ys);
        
        if (best_delta > 0) 
        {
            improved = 1;
            // Добавляем точку Штейнера (c большим ID)
            Point new_point;
            new_point.id = g->point_count + 1000;
            new_point.x = best_x; new_point.y = best_y;
            new_point.type = 's';
            new_point.edges = NULL; new_point.edge_count = 0; new_point.edge_capacity = 0;
            strcpy(new_point.name, "");
            add_point(g, new_point);

            // Перестраиваем MST для нового множества точек
            int mst_edge_count;
            Edge *mst_edges = build_mst(g, &mst_edge_count);
            // Обновляем рёбра в графе
            g->edge_count = 0;
            for (int i = 0; i < mst_edge_count; i++) 
            {
                Edge e = mst_edges[i];
                e.id = g->edge_count + 1;
                add_edge(g, e);
            }
            free(mst_edges);

            // Удаляем точки Штейнера со степенью ≤ 2
            remove_low_degree_steiner(g);
        }
        iteration++;
        if (iteration > 100) break;
    }
}

// ------------------------------------------------------------
// Парсинг JSON
// ------------------------------------------------------------
int read_input_json(const char *filename, Graph *g) 
{
    FILE *f = fopen(filename, "r");
    if (!f) return 0;

    char line[1024];
    int inside_node = 0;
    int reading_nodes = 0;
    int id = 0;
    char name[32] = "";
    int x = 0, y = 0;
    char type = 't';

    while (fgets(line, sizeof(line), f)) 
    {
        // Ищем "node": [
        if (strstr(line, "\"node\"")) 
        {
            reading_nodes = 1;
            continue;
        }
        if (reading_nodes && strstr(line, "]")) 
        {
            reading_nodes = 0;
            break;
        }
        if (reading_nodes && strstr(line, "{")) 
        {
            inside_node = 1;
            name[0] = 0;
            x = y = 0;
            id = 0;
            type = 't';
            continue;
        }
        if (reading_nodes && inside_node && strstr(line, "}")) 
        {
            inside_node = 0;
            // создаём точку
            Point p;
            p.id = id;
            strcpy(p.name, name);
            p.x = x;
            p.y = y;
            p.type = type;
            p.edges = NULL;
            p.edge_count = 0;
            p.edge_capacity = 0;
            add_point(g, p);
            continue;
        }
        if (inside_node) 
        {
            // парсим поля
            if (strstr(line, "\"name\"")) 
            {
                sscanf(line, "%*[^\"]\"%[^\"]\"", name);
            } 
            else if (strstr(line, "\"id\"")) 
            {
                sscanf(line, "%*[^0-9]%d", &id);
            } 
            else if (strstr(line, "\"x\"")) 
            {
                sscanf(line, "%*[^0-9]%d", &x);
            } 
            else if (strstr(line, "\"y\"")) 
            {
                sscanf(line, "%*[^0-9]%d", &y);
            } 
            else if (strstr(line, "\"type\"")) 
            {
                char tstr[10];
                sscanf(line, "%*[^\"]\"%[^\"]\"", tstr);
                if (tstr[0] == 't') type = 't';
                else if (tstr[0] == 's') type = 's';
            }
        }
    }
    fclose(f);
    return 1;
}

// ------------------------------------------------------------
// Вывод результата в JSON
// ------------------------------------------------------------
void write_output_json(const char *filename, Graph *g) 
{
    FILE *f = fopen(filename, "w");
    if (!f) return;

    fprintf(f, "{\n  \"node\": [\n");
    for (int i = 0; i < g->point_count; i++) 
    {
        Point *p = &g->points[i];
        fprintf(f, "    {\n");
        fprintf(f, "      \"id\": %d,\n", p->id);
        fprintf(f, "      \"x\": %d,\n", p->x);
        fprintf(f, "      \"y\": %d,\n", p->y);
        fprintf(f, "      \"type\": \"%c\",\n", p->type);
        // Список рёбер, связаннх с точкой
        fprintf(f, "      \"edges\": [");
        for (int j = 0; j < p->edge_count; j++) 
        {
            if (j > 0) fprintf(f, ", ");
            fprintf(f, "%d", p->edges[j]);
        }
        fprintf(f, "]\n    }");
        if (i < g->point_count - 1) fprintf(f, ",");
        fprintf(f, "\n");
    }
    fprintf(f, "  ],\n  \"edge\": [\n");
    for (int i = 0; i < g->edge_count; i++) 
    {
        Edge *e = &g->edges[i];
        fprintf(f, "    {\n");
        fprintf(f, "      \"id\": %d,\n", e->id);
        fprintf(f, "      \"vertices\": [%d, %d]\n", e->v1, e->v2);
        fprintf(f, "    }");
        if (i < g->edge_count - 1) fprintf(f, ",");
        fprintf(f, "\n");
    }
    fprintf(f, "  ]\n}\n");
    fclose(f);
}

// ------------------------------------------------------------
// Главная функция
// ------------------------------------------------------------
int main(int argc, char *argv[]) 
{
    if (argc < 2) 
    {
        printf("Usage: %s [-m] <test_name.json>\n", argv[0]);
        return 1;
    }

    int modified = 0;
    char *filename = NULL;
    if (argc == 3 && strcmp(argv[1], "-m") == 0) 
    {
        modified = 1;
        filename = argv[2];
    } 
    else if (argc == 2) 
    {
        filename = argv[1];
    } 
    else 
    {
        printf("Invalid arguments\n");
        return 1;
    }

    Graph graph;
    init_graph(&graph);
    if (!read_input_json(filename, &graph)) 
    {
        printf("Error reading input file\n");
        free_graph(&graph);
        return 1;
    }

    // Запускаем базовый или модифицированный алгоритм
    LARGE_INTEGER freq, start, end;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&start);
    if (modified) 
    {
        printf("Running modified algorithm\n");
        i1s_algorithm_modified(&graph);
    } 
    else 
    {
        printf("Running basic I1S algorithm\n");
        i1s_algorithm(&graph);
    }

    QueryPerformanceCounter(&end);
    double time_ms = (double)(end.QuadPart - start.QuadPart) * 1000.0 / freq.QuadPart;

    char outname[256];
    strcpy(outname, filename);
    char *dot = strrchr(outname, '.');
    if (dot) *dot = '\0';
    strcat(outname, "_out.json");

    // Актуализируем списки связности для вывода
    for (int i = 0; i < graph.point_count; i++) 
    {
        graph.points[i].edge_count = 0;
    }
    for (int i = 0; i < graph.edge_count; i++) 
    {
        Edge e = graph.edges[i];
        int idx1 = find_point_index(&graph, e.v1);
        int idx2 = find_point_index(&graph, e.v2);
        if (idx1 != -1 && idx2 != -1) 
        {
            add_edge_to_point(&graph.points[idx1], e.id);
            add_edge_to_point(&graph.points[idx2], e.id);
        }
    }

    int total_len = 0;
    for (int i = 0; i < graph.edge_count; i++) 
    {
        total_len += graph.edges[i].length;
    }
    printf("Total length: %d\n", total_len);
    printf("Total time: %.3f ms\n", time_ms);

    write_output_json(outname, &graph);
    free_graph(&graph);
    printf("Output written to %s\n", outname);
    return 0;
}