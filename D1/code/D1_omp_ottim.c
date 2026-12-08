#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <stdint.h>
#include <omp.h>


// Graph stored in CSR format
// I only store edges (u -> v) where u < v (upper triangular) so this forces every triangle {u, v, w} to appear in one single order (u < v < w), so I never count the same triangle multiple times
typedef struct {
    int v;          // number of vertices
    int e;          // number of unique edges
    int *row;       // row[u] = starting index of node u's neighbors in col
    int *col;       // flat array with all sorted neighbors
} Graph;

// helper function to measure time in seconds 
double get_time(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

//helper function for sorting array 
int helping_qsort(const void *a, const void *b) {
    //in order to store both u and v I use uint64_t as we saw in 'ex2_msort_template.c'
    //here I'm creating the function useful to help me to sort 2 number uint64_t
    uint64_t x = *(const uint64_t *)a;
    uint64_t y = *(const uint64_t *)b;

    if (x < y) return -1;
    if (x > y) return 1;
    return 0;
}

// helper function for sorting simple integers (used to remap vertex IDs)
int helping_qsort_int(const void *a, const void *b) {
    int x = *(const int *)a;
    int y = *(const int *)b;

    if (x < y) return -1;
    if (x > y) return 1;
    return 0;
}

// helper function for sorting runtimes (to compute median and 90th percentile)
int helping_qsort_double(const void *a, const void *b) {
    double x = *(const double *)a;
    double y = *(const double *)b;

    if (x < y) return -1;
    if (x > y) return 1;
    return 0;
}

// Reads a file, removes comments and self-loops
uint64_t *read_file(const char *filename, int *num_edges) {
    //STEP A 
    //FIRST OPTION that came in my mind
    //read the file by ignoring empty lines and comment lines 
    //and count the number of lines taht contain nodes 
    /*
    if (!f) {
        printf("Error while opening file");
        return NULL;
    }
    long num_lines = 0;
    char read_line[256];
    while (fgets(read_line, sizeof(read_line), f)) {
        // Ignore empty lines and comment lines ('#' or '%')
        if (read_line[0] == '#' || read_line[0] == '%' || read_line[0] == '\n' || read_line[0] == '\r')
            continue;
        else num_lines ++; //count the other lines that contain edges 
    }
    fclose(f);*/
    //PROBLEM with first option
    //if the file is very big if i read file two times only to understan the numeber of lines to obtain the number of edges I/O time is duplicate
    //SOLUTION
    //read the file by ignoring empty lines and comment lines and then save into an array called edge_array all edges read from the input file
    FILE *f = fopen(filename, "r");
    if (!f) {
        printf("Error while opening file");
        return NULL;
    }
    int capacity = 1024; // initial capacity of edge_array
    uint64_t *edge_array = malloc(capacity * sizeof(uint64_t));
    if (!edge_array) {
        fclose(f);
        return NULL;
    }

    int k = 0; // index of edge_array in which I'm writing, useful also for counting the exact number of edges without the self loop 
    char read_line[1024];

    while (fgets(read_line, sizeof(read_line), f)) {
        // Ignore empty lines and comment lines ('#' or '%')
        char *p = read_line;
        while (*p == ' ' || *p == '\t') p++; // skip leading spaces or tabs
        if (*p == '#' || *p == '%' || *p == '\n' || *p == '\r' || *p == '\0')
            continue;
        else{
            int u, v; //to read the two nodes (u, v) for each lines 
            if (sscanf(read_line, "%d %d", &u, &v) == 2 && u >= 0 && v >= 0) {//u store the first node and v the second one 
                // If the array is full, double its capacity
                if (k == capacity) {
                    capacity *= 2;
                    uint64_t *tmp = realloc(edge_array, (size_t)capacity * sizeof(uint64_t)); //I use realloc to increase the capacity of edge-array
                    if (!tmp) { // if realloc fails (out of memory), free and exit
                        free(edge_array);
                        fclose(f);
                        return NULL;
                    }
                    edge_array = tmp;
                }

                if (u < v) { //if u is smaller I put it on the left and v on the right 
                    edge_array[k] = ((uint64_t)u << 32) | (uint64_t)v; //[ u | v]
                    k++;
                } else if (u > v) { //if v is smaller I put it on the left and u on the right 
                    edge_array[k] = ((uint64_t)v << 32) | (uint64_t)u; //[ v | u ] 
                    k++;
                }
            }
        }
    }
    if (ferror(f)) {
        printf("Error while reading file\n");
        free(edge_array);
        fclose(f);
        return NULL;
    }
    fclose(f);

    *num_edges = k; // save total number of edges without self loop for main
    return edge_array;
}

//Sorting array of edges to eliminate duplicates 
uint64_t *sorting_edges(uint64_t *edge_array, int *num_edges) {
    //STEP B
    //sort the edge_array to eliminate duplicates
    int k = *num_edges;
    qsort(edge_array, k, sizeof(uint64_t), helping_qsort);

    int m = 0; //count edges without duplicates to save the update num_edges
    for (int i = 0; i < k; i++) {
        if (i == 0 || edge_array[i] != edge_array[i - 1]) {
            edge_array[m] = edge_array[i]; //Save it in the same array in-place in order to not allocate another array and to avoid using extra memory
            m++;
        }
    }

    *num_edges = m;
    return edge_array;
}

//Remap array of edges to help me when I need to create CSR format with col and row
uint64_t *remapping_edges(uint64_t *edge_array, int num_edges, int *num_vertices){
    //STEP C
    // FIRST OPTION THAT CAME IN MY MIND 
    /*
    // 1. Put all nodes into the array help_me (size 2 * num_edges) without duplicates
    int k = num_edges;
    int *help_me = malloc(2 * k * sizeof(int));
    int m = 0; 

    // to save u
    for (int i = 0; i < k; i++) {
        int orig_u = (int)(edge_array[i] >> 32);
        int found = 0;
        for (int j = 0; j < m; j++) {
            if (orig_u == help_me[j]) {
                found = 1;
                break;
            }
        }
        if (found == 0) { // keep u only if it is not already stored in help_me
            help_me[m] = orig_u;
            m++;
        }
    }

    // to save v
    for (int i = 0; i < k; i++) {
        int orig_v = (int)(edge_array[i] & 0xFFFFFFFF);
        int found = 0;
        for (int j = 0; j < m; j++) {
            if (orig_v == help_me[j]) {
                found = 1;
                break;
            }
        }
        if (found == 0) { // keep v only if it is not already stored in help_me
            help_me[m] = orig_v;
            m++;
        }
    }

    // 2. sort the m unique vertices
    qsort(help_me, m, sizeof(int), helping_qsort_int);

    // 3. Create a new uint64_t array called remap with the remapped u and v (from 0 to m-1)
    uint64_t *remap = malloc(k * sizeof(uint64_t));
    for (int i = 0; i < k; i++) {
        int orig_u = (int)(edge_array[i] >> 32);
        int orig_v = (int)(edge_array[i] & 0xFFFFFFFF);
        int new_u = 0, new_v = 0;

        for (int j = 0; j < m; j++) {
            if (orig_u == help_me[j]) new_u = j;
            if (orig_v == help_me[j]) new_v = j;
        }
        remap[i] = ((uint64_t)new_u << 32) | (uint64_t)new_v;
    }
    */

    // PROBLEM of the first option:
    // To remap arbitrary vertex IDs into a contiguous range [0, n-1], a naive linear search over the unique vertex list for each edge would require O(E*n) operations, creating a severe bottleneck on large graphs
    // SOLUTION:
    // Instead, I collect all 2E edge endpoints into an auxiliary array, sort them with qsort in O(E log E) time, and remove duplicates in a single O(E) linear pass. Because the resulting vertex array is sorted, each edge endpoint is then remapped to its compact index via binary search in O(log n) time, lowering the overall remapping complexity to O(E log n).
    
    // 1. Put all nodes into help_me (size 2 * num_edges)
    int k = num_edges;
    int *help_me = malloc((size_t)2 * k * sizeof(int));
    if (!help_me) {
        free(edge_array);
        return NULL;
    }

    for (int i = 0; i < k; i++) {
        help_me[2 * i]     = (int)(edge_array[i] >> 32); //save u
        help_me[2 * i + 1] = (int)(edge_array[i] & 0xFFFFFFFF); //save v
    }

    // 2. Sort help_me and eliminate duplicate vertices
    qsort(help_me, 2 * k, sizeof(int), helping_qsort_int);
    int m = 0;
    for (int i = 0; i < 2 * k; i++) {
        if (i == 0 || help_me[i] != help_me[i - 1]) {
            help_me[m] = help_me[i];
            m++;
        }
    }

    // 3.  Remap u and v (from 0 to m-1) with binary search and overwrite it in the edge_array
    for (int i = 0; i < k; i++) {
        int orig_u = (int)(edge_array[i] >> 32); //to save original u
        int orig_v = (int)(edge_array[i] & 0xFFFFFFFF); //to save oringinal v
        int new_u = 0; 
        int new_v = 0;

        //binary search
        //to save u
        int left = 0, right = m - 1;
        while (left <= right) {
            int mid = left + (right - left) / 2;
            if (help_me[mid] == orig_u) { new_u = mid; break; }
            else if (help_me[mid] < orig_u) left = mid + 1;
            else right = mid - 1;
        }
        //binary search
        //to save v
        left = 0; right = m - 1;
        while (left <= right) {
            int mid = left + (right - left) / 2;
            if (help_me[mid] == orig_v) { new_v = mid; break; }
            else if (help_me[mid] < orig_v) left = mid + 1;
            else right = mid - 1;
        }

        edge_array[i] = ((uint64_t)new_u << 32) | (uint64_t)new_v; //put the remapped number into edge_array
    }

    
    free(help_me); // free help_me array because now all remapped edges are inside edge_array
    *num_vertices = m;  // save total number of vertices for main
    return edge_array;
}

//Create the col and row arrays based on the CSR model
Graph create_CSR(uint64_t *edge_array, int num_edges, int num_vertices){
    //STEP D
    //create array col and row
    // Since remapping onto the sorted array help_me preserves relative order (u1 < u2 => new_u1 < new_u2), edge_array stays lexicographically sorted, so each vertex's neighbors in g.col are already sorted.

    //1. Allocate Graph arrays 
    Graph g;
    g.v= num_vertices;
    g.e = num_edges;
    g.col = malloc(num_edges * sizeof(int));
    g.row = malloc((num_vertices + 1) * sizeof(int));

    int *count = malloc(num_vertices * sizeof(int));
    if (!g.col || !g.row || !count) {
        free(g.col);
        free(g.row);
        free(count);
        g.col = NULL;
        g.row = NULL;
        return g;
    }

    for (int i = 0; i < num_vertices; i++) { //initializing the array count to store how many node are connected to the vertice u
        count[i] = 0;
    }

    //2. fill col
    for (int i = 0; i < num_edges; i++) {
        int u = (int)(edge_array[i] >> 32);
        int v = (int)(edge_array[i] & 0xFFFFFFFF);
        g.col[i] = v; // store neighbor v in col
        count[u]++;   // count all number of edges for a specific u
    }

    //3. Build row by summing the counts step by step based on partial sum
    g.row[0] = 0;
    for (int u = 1; u <= num_vertices; u++) {
        g.row[u] = g.row[u-1] + count[u-1];
    }
    free(count);

    return g;
}
// Compute and print undirected degree statistics (min, avg, max)
void print_degree_stats(Graph g) {
    if (g.v <= 0) return;

    int *deg = calloc((size_t)g.v, sizeof(int)); //I use calloc to allocate and inizialize it equal to 0
    if (!deg) return;

    for (int u = 0; u < g.v; u++) {
        for (int i = g.row[u]; i < g.row[u + 1]; i++) {
            int v = g.col[i];
            //if I find u->v I need to increase both the degree of u and also the degree of v
            deg[u]++; //to calculate deg of u I save it in position u
            deg[v]++; //to calculate deg of v I save it in position v
        }
    }

    int min_deg = deg[0];
    int max_deg = deg[0];
    for (int i = 1; i < g.v; i++) { //to find min and max deg
        if (deg[i] < min_deg) min_deg = deg[i];
        if (deg[i] > max_deg) max_deg = deg[i];
    }

    printf("Degree (min/avg/max): %d / %.2f / %d\n", min_deg, (2.0 * g.e) / g.v, max_deg);
    free(deg);
}

// Method 0: Count exact triangles (u, v, w) with u < v < w using Two-Pointer intersection
long long count_triangles(Graph g) {
    long long count = 0;
    
    // 3 steps

    // OpenMP Parallelization:
    // Partitioning: I parallelize the outer loop over vertices u because iterations are completely independent
    // Communication: the graph g (g.v, g.row, g.col) is shared and accessed strictly read-only so I don't need locks, while all loop-local variables (u_start, u_end, i, v, v_start, v_end, a, b) are private to each thread
    // Agglomeration: reduction(+:count) gives each thread a private accumulator initialized to 0 (preventing race conditions without locks or shared per-thread arrays) and sums all partial counts at the implicit barrier at the end of the loop
    // Mapping: with schedule(runtime) I want to test static, dynamic, and guided policies via OMP_SCHEDULE without recompiling, which is crucial to handle load imbalance caused by high-degree hub vertices
    #pragma omp parallel for reduction(+:count) schedule(runtime)
    for (int u = 0; u < g.v - 1; u++) {// 1. Loop over the first vertex u
        int u_start = g.row[u];       // start index of u's neighbors in col
        int u_end   = g.row[u + 1];   // end index of u's neighbors in col

        // 2. Loop over each neighbor v of u
        for (int i = u_start; i < u_end; i++) {
            int v       = g.col[i];         // vertex of the triangle u < v
            int v_start = g.row[v];         // start index of v's neighbors in col
            int v_end   = g.row[v + 1];     // end index of v's neighbors in col

            // 3. Two-pointer intersection using indices 'a' and 'b' to find common neighbors w (having u<v<w)
            int a = i + 1; //I start at i + 1 because g.col is sorted so v is at index i, so all neighbors of u from i + 1to u_end are strictly greater than v
            int b = v_start;

            while (a < u_end && b < v_end) {
                if (g.col[a] == g.col[b]) {
                    // Common neighbor w found (u, v, w) with u < v < w forms a triangle
                    count++;
                    a++;
                    b++;
                } else if (g.col[a] < g.col[b]) {
                    // Advance pointer a in u's neighbor list
                    a++;
                } else {
                    // Advance pointer b in v's neighbor list
                    b++;
                }
            }
        }
    }

    return count;
}

//Method 1: Count exact triangles using Binary Search on the longer neighbor list
long long count_triangles_bsearch(Graph g) {
    long long count = 0;
    
    //3 steps

    // Same OpenMP strategy as Two-Pointer: independent outer loop over u, read-only shared CSR graph, private local indices, and reduction(+:count) to avoid race conditions
    #pragma omp parallel for reduction(+:count) schedule(runtime)
    for (int u = 0; u < g.v - 1; u++) {// 1. Loop over the first vertex u
        int u_start = g.row[u];       // start index of u's neighbors in col
        int u_end   = g.row[u + 1];   // end index of u's neighbors in col

        // 2. Loop over each neighbor v of u
        for (int i = u_start; i < u_end; i++) {
            int v       = g.col[i];         // vertex of the triangle u < v
            int v_start = g.row[v];         // start index of v's neighbors in col
            int v_end   = g.row[v + 1];     // end index of v's neighbors in col

            int a_start = i + 1; // neighbors of u strictly greater than v
            //calculate the lenght of the two lists
            int len_u = u_end - a_start;
            int len_v = v_end - v_start;
            if (len_u <= 0 || len_v <= 0) continue;

            // 3. Choose the shorter list (s) to iterate over, and binary-search in the longer list (l)
            int s_start, s_end, l_start, l_end; //s=short list and l=long list 
            if (len_u <= len_v) { //if list of u is shorter than list of v
                s_start = a_start; s_end = u_end;
                l_start = v_start; l_end = v_end;
            } else { //if list of v is shorter than list of u
                s_start = v_start; s_end = v_end;
                l_start = a_start; l_end = u_end;
            }
            //for each element w of the short list I check in the long list
            for (int idx = s_start; idx < s_end; idx++) { 
                int w = g.col[idx];
                int left = l_start, right = l_end - 1; //two extremes of the long list
                while (left <= right) {
                    int mid = left + (right - left) / 2;
                    if (g.col[mid] == w) { //if it's true i find the cooomn neighbor (u, v, w)
                        count++;
                        break; //I can finish here because I know there aren't duplicates
                    //if not 
                    } else if (g.col[mid] < w) { //I check the right part of the long list if value of the node is smaller than the value of the node w
                        left = mid + 1;
                    } else {//I check the left part of the long list if the value of the node is bigger than the value of the node w
                        right = mid - 1;
                    }
                }
            }
        }
    }

    return count;
}


int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Usage: %s <graph_file> [algo: 0=two-pointer, 1=binary-search]\n", argv[0]);
        return 1;
    }

    //to choose which type of method (Two-pointer or binary-search)
    int algo = 0;
    if (argc >= 3) {
        algo = atoi(argv[2]);
        if (algo != 0 && algo != 1) {
            printf("Error: algo must be 0 (two-pointer) or 1 (binary-search)\n");
            return 1;
        }
    }
    int num_edges = 0;
    int num_vertices = 0;

    // Measure I/O + Preprocessing + CSR time separately
    double t0 = get_time();
    uint64_t *array = read_file(argv[1], &num_edges);
    if (!array) {
        return 1;
    }
    array = sorting_edges(array, &num_edges);
    array = remapping_edges(array, num_edges, &num_vertices);
    if (!array) {
        return 1;
    }

    Graph g = create_CSR(array, num_edges, num_vertices);
    free(array);
    if (!g.row || !g.col) {
        return 1;
    }
    double t1 = get_time();

    // Warm-up run (not timed)
    long long triangles = (algo == 1) ? count_triangles_bsearch(g) : count_triangles(g);

    // 7 timed runs for median and 90th percentile
    int num_runs = 7;
    double times[7];
    for (int r = 0; r < num_runs; r++) {
        double ts = get_time();
        triangles = (algo == 1) ? count_triangles_bsearch(g) : count_triangles(g);
        double te = get_time();
        times[r] = te - ts;
    }

    qsort(times, num_runs, sizeof(double), helping_qsort_double);
    
    const char *sched = getenv("OMP_SCHEDULE");
    if (!sched) sched = "default";
    const char *bind = getenv("OMP_PROC_BIND");
    if (!bind) bind = "default";

    // printf of everything I need
    printf("Dataset             : %s\n", argv[1]);
    printf("Algorithm           : %s\n", (algo == 1) ? "Binary-Search" : "Two-Pointer");
    printf("Threads / Sched     : %d | %s | bind=%s\n", omp_get_max_threads(), sched, bind);
    printf("Vertices (v)        : %d\n", g.v);
    printf("Unique edges (e)    : %d\n", g.e);
    //print_degree_stats(g); 
    //I put it as a comment because I have already calucte it in the file D1_seq and it doesn't change
    printf("Triangles           : %lld\n", triangles);
    printf("I/O + CSR time      : %.6f s\n", t1 - t0);
    printf("Omp Median time     : %.6f s\n", times[3]);
    printf("Omp 90th perc.      : %.6f s\n", times[6]);
    printf("Raw times           : ");
    for (int r = 0; r < num_runs; r++) {
        printf("%.6f ", times[r]);
    }
    printf("\n");

    free(g.row);
    free(g.col);
    return 0;
}    

