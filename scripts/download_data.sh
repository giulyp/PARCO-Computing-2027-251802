#!/bin/bash
set -e

mkdir -p data
cd data

URLS=(
  "https://snap.stanford.edu/data/ca-GrQc.txt.gz"
  "https://snap.stanford.edu/data/email-Enron.txt.gz"
  "https://snap.stanford.edu/data/bigdata/communities/com-amazon.ungraph.txt.gz"
  "https://snap.stanford.edu/data/bigdata/communities/com-dblp.ungraph.txt.gz"
  "https://snap.stanford.edu/data/roadNet-PA.txt.gz"
)

for url in "${URLS[@]}"; do
  file=$(basename "$url")
  if [ ! -f "${file%.gz}" ]; then
    echo "Downloading $file..."
    curl -L -O "$url"
    gunzip -f "$file"
  fi
done

echo "All 5 SNAP datasets are ready in data/."

