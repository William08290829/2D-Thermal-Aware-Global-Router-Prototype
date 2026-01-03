extern "C" {
#include "temperature_grid.h"
}

#include "temper.hpp"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#include <unistd.h>

static bool validate_b2gmap(const grid_model_t *g) {
    int bad_layers = 0;
    for (int n = 0; n < g->n_layers; ++n) {
        if (!g->layers[n].b2gmap) {
            std::cerr << "layer " << n << " b2gmap is null\n";
            bad_layers++;
            continue;
        }
        int null_cells = 0;
        for (int i = 0; i < g->rows; ++i) {
            for (int j = 0; j < g->cols; ++j) {
                if (!g->layers[n].b2gmap[i][j]) {
                    null_cells++;
                }
            }
        }
        if (null_cells > 0) {
            std::cerr << "layer " << n << " has " << null_cells
                      << " empty grid cells\n";
            bad_layers++;
        }
    }
    return bad_layers == 0;
}

static bool load_ptrace_avg_to_layer(const char *ptrace_path, const flp_t *flp_layer,
                                     double *power, int offset) {
    std::ifstream in(ptrace_path);
    if (!in) {
        std::cerr << "failed to open ptrace: " << ptrace_path << "\n";
        return false;
    }

    std::string line;
    std::vector<std::string> header;
    while (std::getline(in, line)) {
        if (!line.empty() && line.find_first_not_of(" \t\r\n") != std::string::npos) {
            std::istringstream hs(line);
            std::string name;
            while (hs >> name) {
                header.push_back(name);
            }
            break;
        }
    }
    if (header.empty()) {
        std::cerr << "ptrace header missing: " << ptrace_path << "\n";
        return false;
    }

    std::unordered_map<std::string, int> header_idx;
    header_idx.reserve(header.size());
    for (int i = 0; i < static_cast<int>(header.size()); ++i) {
        header_idx[header[i]] = i;
    }

    std::vector<double> sums(header.size(), 0.0);
    int rows = 0;
    while (std::getline(in, line)) {
        if (line.empty() || line.find_first_not_of(" \t\r\n") == std::string::npos) {
            continue;
        }
        std::istringstream ls(line);
        for (int i = 0; i < static_cast<int>(header.size()); ++i) {
            double val = 0.0;
            if (!(ls >> val)) {
                std::cerr << "ptrace row has fewer columns than header\n";
                return false;
            }
            sums[i] += val;
        }
        rows++;
    }

    if (rows == 0) {
        std::cerr << "ptrace has no data rows: " << ptrace_path << "\n";
        return false;
    }

    for (int i = 0; i < flp_layer->n_units; ++i) {
        const char *unit_name = flp_layer->units[i].name;
        auto it = header_idx.find(unit_name);
        if (it == header_idx.end()) {
            std::cerr << "unit not found in ptrace header: " << unit_name << "\n";
            power[offset + i] = 0.0;
            continue;
        }
        power[offset + i] = sums[it->second] / rows;
    }

    return true;
}

static std::string find_first_flp_in_lcf(const std::string &lcf_path) {
    std::ifstream in(lcf_path);
    if (!in) {
        std::cerr << "failed to open lcf: " << lcf_path << "\n";
        return "";
    }
    std::string line;
    int field = 0;
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        std::string tok;
        if (!(ls >> tok)) {
            continue;
        }
        if (!tok.empty() && tok[0] == '#') {
            continue;
        }
        if (field == 6) {
            return tok;
        }
        field = (field + 1) % 7;
    }
    return "";
}

static bool dump_steady_temp_grid_layer(const grid_model_t *g, int layer,
                                        const std::filesystem::path &file) {
    if (!g->r_ready || !g->last_steady) {
        std::cerr << "grid model not ready for steady dump\n";
        return false;
    }
    FILE *fp = fopen(file.c_str(), "w");
    if (!fp) {
        std::cerr << "error: " << file << " could not be opened for writing\n";
        return false;
    }
    for (int i = 0; i < g->rows; ++i) {
        for (int j = 0; j < g->cols; ++j) {
            fprintf(fp, "%d\t%.2f\n", i * g->cols + j,
                    g->last_steady->cuboid[layer][i][j]);
        }
    }
    fclose(fp);
    return true;
}

static int infer_grid_dim_from_flp(const flp_t *flp) {
    if (!flp || flp->n_units <= 0) {
        return 0;
    }
    int root = static_cast<int>(std::sqrt(static_cast<double>(flp->n_units)) + 0.5);
    if (root * root == flp->n_units) {
        return root;
    }
    return 0;
}

std::vector<std::vector<double>> hotspot_temperature_grid(
    const thermalFiles& files,
    std::vector<std::vector<double>>& interconnect_power_map
) {
    const std::string& lcf_path = files.lcf_path;
    const std::string& materials_path = files.materials_path;
    const std::string& silicon_ptrace_path = files.silicon_ptrace_path;
    const std::string& out_path = files.out_path;
    const std::string& grid_out_path = files.grid_out_path;
    const std::string& grid_out_all_dir = files.grid_out_all_dir;

    std::vector<std::vector<double>> empty;
    if (lcf_path.empty() || materials_path.empty() ||
        silicon_ptrace_path.empty() || out_path.empty()) {
        std::cerr << "hotspot_temperature_grid: missing required path\n";
        return empty;
    }

    std::filesystem::path orig_dir = std::filesystem::current_path();
    auto restore_cwd = [&]() {
        std::error_code ec;
        std::filesystem::current_path(orig_dir, ec);
        if (ec) {
            std::cerr << "failed to restore cwd: " << orig_dir << "\n";
        }
    };

    std::filesystem::path lcf_fs = std::filesystem::absolute(lcf_path);
    std::filesystem::path materials_fs = std::filesystem::absolute(materials_path);
    std::filesystem::path silicon_ptrace_fs = std::filesystem::absolute(silicon_ptrace_path);
    std::filesystem::path out_fs = std::filesystem::absolute(out_path);
    std::filesystem::path grid_out_fs;
    if (!grid_out_path.empty()) {
        grid_out_fs = std::filesystem::absolute(grid_out_path);
    }
    std::filesystem::path grid_out_all_fs;
    if (!grid_out_all_dir.empty()) {
        grid_out_all_fs = std::filesystem::absolute(grid_out_all_dir);
        std::error_code ec;
        std::filesystem::create_directories(grid_out_all_fs, ec);
        if (ec) {
            std::cerr << "failed to create grid_out_all dir: " << grid_out_all_fs << "\n";
            restore_cwd();
            return empty;
        }
    }
    std::filesystem::path lcf_dir = lcf_fs.parent_path();
    if (!lcf_dir.empty()) {
        std::error_code ec;
        std::filesystem::current_path(lcf_dir, ec);
        if (ec) {
            std::cerr << "failed to chdir to " << lcf_dir << "\n";
            restore_cwd();
            return empty;
        }
    }

    materials_list_t materials;
    default_materials(&materials);
    materials_add_from_file(&materials, (char*)materials_fs.c_str());

    thermal_config_t config = default_thermal_config();
    std::strncpy(config.model_type, "grid", STR_SIZE);
    std::string lcf_for_model = lcf_fs.filename().string();
    std::strncpy(config.grid_layer_file, lcf_for_model.c_str(), STR_SIZE);
    config.grid_rows = 32;
    config.grid_cols = 32;

    // 用 LCF 第一層的 flp 當 placeholder
    std::string first_flp = find_first_flp_in_lcf(lcf_for_model);
    if (first_flp.empty()) {
        std::cerr << "failed to locate first flp in lcf\n";
        restore_cwd();
        return empty;
    }
    flp_t *flp = read_flp((char*)first_flp.c_str(), 0, 0);
    int inferred = infer_grid_dim_from_flp(flp);
    if (inferred > 0) {
        config.grid_rows = inferred;
        config.grid_cols = inferred;
    }

    RC_model_t *model = alloc_RC_model(&config, flp, /*microchannel*/NULL,
                                       &materials, /*detailed_3D*/0,
                                       /*use_microchannels*/0);

    populate_R_model(model, flp);
    // 若要 transient 才需要
    populate_C_model(model, flp);

    grid_model_t *g = nullptr;
    if (model->type == GRID_MODEL) {
        g = model->grid;
        std::cerr << "grid rows/cols: " << g->rows << " x " << g->cols << "\n";
        std::cerr << "layers: " << g->n_layers << "\n";
        std::cerr << "total_n_blocks: " << g->total_n_blocks << "\n";
        if (!validate_b2gmap(g)) {
            std::cerr << "b2gmap has empty cells; check floorplans cover the full die\n";
            delete_RC_model(model);
            free_flp(flp, 0, 0);
            free_materials(&materials);
            restore_cwd();
            return empty;
        }
    }

    double *power = hotspot_vector(model);
    double *temp  = hotspot_vector(model);

    // power 向量順序要跟 LCF 的 layer 順序一致；
    // 每層內的單元順序跟該層 flp 檔案一致。
    if (!g || g->n_layers < 3) {
        std::cerr << "expected at least 3 layers in lcf\n";
        delete_RC_model(model);
        free_flp(flp, 0, 0);
        free_materials(&materials);
        restore_cwd();
        return empty;
    }
    flp_t *flp0 = g->layers[0].flp;
    flp_t *flp1 = g->layers[1].flp;
    flp_t *flp2 = g->layers[2].flp;

    int offset = 0;

    // layer 0: interconnect
    for (int i = 0; i < flp0->n_units; ++i) {
        const char *name = flp0->units[i].name; // e.g., INTC_05_12
        int y = 0, x = 0;
        if (sscanf(name, "INTC_%d_%d", &y, &x) == 2) {
            power[offset + i] = interconnect_power_map[y][x];
        } else {
            power[offset + i] = 0.0;
        }
    }
    offset += flp0->n_units;

    // layer 1: silicon (fill from ptrace average)
    bool ok = load_ptrace_avg_to_layer(silicon_ptrace_fs.c_str(),
                                       flp1, power, offset);
    offset += flp1->n_units;

    // layer 2: TIM (Power=N) => 0
    for (int i = 0; i < flp2->n_units; ++i) {
        power[offset + i] = 0.0;
    }


    if (!ok) {
        std::cerr << "failed to load silicon ptrace\n";
    } else {
        steady_state_temp(model, power, temp);
        dump_temp(model, temp, (char*)out_fs.c_str());
        if (!grid_out_path.empty()) {
            dump_steady_temp_grid(model->grid, (char*)grid_out_fs.c_str());
        }
        if (!grid_out_all_dir.empty()) {
            bool all_ok = true;
            for (int n = 0; n < g->n_layers; ++n) {
                std::filesystem::path out = grid_out_all_fs /
                    ("layer_" + std::to_string(n) + ".grid.steady");
                if (!dump_steady_temp_grid_layer(g, n, out)) {
                    all_ok = false;
                }
            }
            if (!all_ok) {
                std::cerr << "failed to write one or more per-layer grid outputs\n";
            }
        }
    }
    // 或 compute_temp(...) 做 transient

    std::vector<std::vector<double>> temp_map;
    if (ok && g && g->last_steady) {
        int layer_idx = 0; // default to first layer in LCF (often interconnect)
        temp_map.assign(g->rows, std::vector<double>(g->cols, 0.0));
        for (int y = 0; y < g->rows; ++y) {
            for (int x = 0; x < g->cols; ++x) {
                temp_map[y][x] = g->last_steady->cuboid[layer_idx][y][x];
            }
        }
    }

    free_dvector(power);
    free_dvector(temp);
    delete_RC_model(model);
    free_flp(flp, 0, 0);
    free_materials(&materials);
    restore_cwd();
    return temp_map;
}
