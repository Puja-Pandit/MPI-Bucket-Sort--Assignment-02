#!/bin/bash
#SBATCH --job-name=bucketsort
#SBATCH --partition=short
#SBATCH --nodes=1
#SBATCH --ntasks-per-node=8
#SBATCH --time=00:10:00
#SBATCH --output=slurm-%j.out

module load openmpi4/intel-openapi/64/4.1.8-with-ucx

echo "=========================================="
echo "Job ID:  $SLURM_JOB_ID"
echo "Node:    $SLURM_NODELIST"
echo "Tasks:   $SLURM_NTASKS"
echo "=========================================="

N=8000000   # 8 million floats — must be divisible by max p

echo ""
echo "--- Sequential reference ---"
./seq_bucketsort $N

echo ""
echo "--- Parallel runs (Amdahl's Law data) ---"
for NP in 1 2 4 8; do
    echo ""
    echo "==> np=$NP"
    mpirun -np $NP ./bucketsort $N
done
