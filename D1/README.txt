Deliverable 1: Parallel Triangle Counting with OpenMP
Author: Giulia Possamai
Matricola: 251802
Course: Introduction to Parallel Computing (A.Y. 2026/2027)

1. Folder Structure

D1/
  README.txt
  D1_report.pdf
  code/
    D1_seq_ottim.c            (sequential C code: Two-Pointer and Binary-Search)
    D1_omp_ottim.c            (parallel OpenMP C code: Two-Pointer and Binary-Search)
  tests/
    test1.txt                 (small K4 graph: 4 vertices, 6 edges, 4 triangles)
    test2.txt                 (small graph with non-contiguous IDs: 4 vertices, 5 edges, 2 triangles)
  scripts/
    download_data.sh          (script to download and extract the 5 SNAP datasets into data/)
    job_D1.pbs                (PBS batch script used on hpc3 to compile and run all tests)
    plot_results.py           (Python script that reads D1_results.out and generates the 4 figures)
  results/
    D1_results.out            (raw timing results and triangle counts from the cluster)
    D1_results.err            (module logs and OMP_DISPLAY_AFFINITY output)
  figures/
    fig1_strong_scaling.png
    fig2_scheduling_chunk.png
    fig3_tp_vs_bsearch.png
    fig4_affinity_numa.png


2. How the code was compiled and tested
All experiments were run on the UniTN hpc3 cluster using GCC 13.3.0.
First, I compiled the sequential baseline and tested the code on the two small graphs in tests/ to check that the triangle counts were right (argument 0 runs Two-Pointer, argument 1 runs Binary-Search):

  gcc -O3 -march=native -Wall code/D1_seq_ottim.c -o code/D1_seq_ottim
  ./code/D1_seq_ottim tests/test1.txt 0
  ./code/D1_seq_ottim tests/test2.txt 0
  ./code/D1_seq_ottim tests/test1.txt 1
  ./code/D1_seq_ottim tests/test2.txt 1
test1.txt has 4 vertices, 6 edges and 4 triangles. test2.txt has 4 vertices, 5 edges and 2 triangles.

Then, to run all benchmarks on the 5 real datasets, I downloaded the datasets and submitted the PBS job on a compute node with:

  ./scripts/download_data.sh
  qsub scripts/job_D1.pbs

The job script loads GCC/13.3.0 and compiles both files automatically. 
The sequential version is compiled without -fopenmp (gcc -O3 -march=native -Wall code/D1_seq_ottim.c -o code/D1_seq_ottim) to avoid any OpenMP runtime overhead,
while the parallel version is compiled with -fopenmp (gcc -O3 -march=native -Wall -fopenmp code/D1_omp_ottim.c -o code/D1_omp_ottim). 
After compiling, the script sets OMP_PLACES=cores, OMP_PROC_BIND (close and spread), OMP_SCHEDULE, and OMP_NUM_THREADS (1, 2, 4, 8, 16, 32), running 1 warm-up plus 7 timed runs to obtain 150 unique configurations (across 164 logged runs) and saving everything in results/.


3. Datasets and preprocessing
I downloaded 5 undirected graphs from the Stanford SNAP repository into a local data/ folder (not included here because the files are too big):

  ca-GrQc (5,241 vertices, 14,484 edges, 48,260 triangles): https://snap.stanford.edu/data/ca-GrQc.html
  email-Enron (36,692 vertices, 183,831 edges, 727,044 triangles): https://snap.stanford.edu/data/email-Enron.html
  com-amazon (334,863 vertices, 925,872 edges, 667,129 triangles): https://snap.stanford.edu/data/com-Amazon.html
  com-dblp (317,080 vertices, 1,049,866 edges, 2,224,385 triangles): https://snap.stanford.edu/data/com-DBLP.html
  roadNet-PA (1,088,092 vertices, 1,541,898 edges, 67,150 triangles): https://snap.stanford.edu/data/roadNet-PA.html

Before counting triangles, the C program cleans the input graph in memory (functions read_file, sorting_edges, remapping_edges, create_CSR). 
It skips comment lines starting with # or % and self-loops (u == v), orients every edge with u < v packing the two endpoints into a uint64_t integer, sorts the edges and removes duplicates, remaps vertex IDs contiguously from 0 to |V|-1, and builds the CSR arrays row and col.


4. How to regenerate the figures
From the main folder, run:

  python3 scripts/plot_results.py

The script parses results/D1_results.out, checks that the triangle count is identical across all runs of the same dataset, and saves the 4 PNG figures inside figures/.

Note on repeated runs in D1_results.out:
Because job_D1.pbs tests the baseline dynamic,64 (close) configuration across multiple experiment phases (strong scaling, chunk-size comparison, and NUMA affinity), D1_results.out contains 164 logged blocks for 150 unique configurations. For consistency, plot_results.py selects the first logged occurrence of each configuration (from the main strong-scaling sweep), whereas minor sub-millisecond variations (~0.1–0.2 ms) across repeated blocks reflect normal run-to-run scheduling jitter on the cluster.


5. AI usage disclosure
I used Google Gemini for two supporting tasks: 
- choosing the 5 benchmark graphs from SNAP, 
- writing the Python plotting script in order to create the 4 graphs from results/D1_results.out.

All the C and OpenMP code, the CSR representation, the parallel design, the cluster experiments and the analysis in the report were done by me.

Prompt used to choose the datasets:
"Can you suggest 5 undirected graphs from Stanford SNAP of different sizes and degree distributions (some with high-degree hubs and some more uniform) to test OpenMP triangle counting in C?"

Prompt used for the plotting script:  
"I just finished running all my OpenMP triangle counting benchmarks on the cluster and saved the raw output in results/D1_results.out. Can you write a clean Python script using matplotlib and numpy that parses this log file, verifies that the detected triangle count is always identical across every algorithm and thread configuration for each dataset (raising an error if there is any mismatch), and generates 4 high-resolution PNG plots inside figures/ for my IEEE report?
Specifically, I need:
1. fig1_strong_scaling.png: two side-by-side subplots showing relative speedup ($T_1/T_P$ vs ideal) and parallel efficiency (%) from 1 to 32 threads for Two-Pointer with dynamic,64 and close binding across all 5 SNAP graphs;
2. fig2_scheduling_chunk.png: a bar chart comparing relative speedup at 32 threads between static, guided, and dynamic,64 across all datasets, next to a chunk-size sensitivity line plot (dynamic,1, dynamic,16, dynamic,64, dynamic,256, guided,64) in milliseconds for email-Enron and com-dblp;
3. fig3_tp_vs_bsearch.png: a log-scale bar chart comparing Two-Pointer vs Binary-Search runtime at 32 threads on all 5 graphs, next to a log-scale strong scaling curve (1 to 32 threads) comparing the two algorithms on com-dblp and email-Enron;
4. fig4_affinity_numa.png: two log-scale subplots comparing OMP_PROC_BIND=close vs spread from 1 to 32 threads on com-dblp and roadNet-PA.
Make sure the script resolves paths automatically from the project root and creates the figures/ folder if it doesn't exist."