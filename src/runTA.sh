cd src
make clean && make
../bin/hw4 ../testcase/public1_32_uniform.txt ../output/public1_32_TA.out \
  --lcf ./ThermalFiles/my_example.lcf \
  --m ./ThermalFiles/example.materials \
  --sp ./ThermalFiles/silicon_layer_example.ptrace \
  --o ../output/my.steady \
  --grid_out ../output/my.grid.steady \
  --grid_out_all ../output/grid_layers

../verifier/verify \
    ../testcase/public1_32_uniform.txt \
    ../output/public1_32_TA.out

./scripts/split_grid_steady.py ../output/my.grid.steady 5 32 32
./scripts/grid_thermal_map.py \
  ./ThermalFiles/interconnect.flp \
  ../output/grid_layers/layer_0.grid.steady \
  32 32 ../output/metal_layer.png

cd ./scripts
python ./plot_routing_solution.py \
    ../../testcase/public1_32_uniform.txt \
    ../../output/public1_32_TA.out \
    --out-img ../../output/public1_32_TA.png

# Plot all outputs under output_iter
mkdir -p ../../output/output_wire_iter/plots
for f in ../../output/output_wire_iter/*.out; do
  [ -e "$f" ] || continue
  base=$(basename "$f" .out)
  python ./plot_routing_solution.py \
      ../../testcase/public1_32_uniform.txt \
      "$f" \
      --out-img "../../output/output_wire_iter/plots/${base}.png"
done

# Plot layer0 thermal maps for all grid_layers_*_percent directories
for d in ../../output/output_temp_iter/grid_layers_*_percent; do
  [ -d "$d" ] || continue
  layer0="${d}/layer_0.grid.steady"
  [ -f "$layer0" ] || continue
  base=$(basename "$d")
  python ./grid_thermal_map.py \
      ../ThermalFiles/interconnect.flp \
      "$layer0" \
      32 32 "../../output/output_temp_iter/${base}_layer0.png"
done
