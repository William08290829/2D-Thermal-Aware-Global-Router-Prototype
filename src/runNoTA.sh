cd src
make clean && make
../bin/hw4 ../testcase/public1_32_uniform.txt ../output/public1_32.out \
  --lcf ./ThermalFiles/my_example.lcf \
  --m ./ThermalFiles/example.materials \
  --sp ./ThermalFiles/silicon_layer_example.ptrace \
  --o ../output/my.steady \
  --grid_out ../output/my.grid.steady \
  --grid_out_all ../output/grid_layers

../verifier/verify \
    ../testcase/public1_32_uniform.txt \
    ../output/public1_32.out

./scripts/split_grid_steady.py ../output/my.grid.steady 5 32 32
./scripts/grid_thermal_map.py \
  ./ThermalFiles/interconnect.flp \
  ../output/grid_layers/layer_0.grid.steady \
  32 32 ../output/metal_layer.png

cd ./scripts
python ./plot_routing_solution.py \
    ../../testcase/public1_32_uniform.txt \
    ../../output/public1_32.out \
    --out-img ../../output/public1_32.png