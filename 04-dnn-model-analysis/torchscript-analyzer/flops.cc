#include <torch/script.h>
#include <iostream>
#include <iomanip>
#include <memory>
#include <string>
#include <vector>
#include <map>
#include <unordered_map>
#include <algorithm>

struct ComputationInfo {
    std::string layer_name;
    std::vector<int64_t> input_shape;
    std::vector<int64_t> output_shape;
    std::vector<int64_t> weight_shape;
    int64_t flops;
    std::string operation_type;
};

class ComputationAnalyzer {
private:
    torch::jit::script::Module module;
    std::string model_name;
    std::vector<ComputationInfo> computations;
    int64_t total_flops = 0;
    bool is_modified_model;

public:
    ComputationAnalyzer(const std::string& model_path, const std::string& name): model_name(name) {
        module = torch::jit::load(model_path);
        is_modified_model = false;
        
        for (const auto& param : module.named_parameters()) {
            if (param.name.find("features.0.conv1.weight") != std::string::npos) {
                is_modified_model = true;
                break;
            }
        }
    }

    void analyze() {
        computations.clear();
        total_flops = 0;
        
        buildComputationInformation();
        printResults();
    }

private:
    int64_t calculateConvFlops(const std::vector<int64_t>& input_shape, 
                             const std::vector<int64_t>& weight_shape, 
                             const std::vector<int64_t>& output_shape) {
        int64_t batch_size = input_shape[0];
        int64_t input_channels = input_shape[1];
        int64_t output_channels = output_shape[1];
        int64_t output_height = output_shape[2];
        int64_t output_width = output_shape[3];
        int64_t kernel_h = weight_shape[2];
        int64_t kernel_w = weight_shape[3];
        
        int64_t ops_per_element = 2 * kernel_h * kernel_w * input_channels;
        int64_t total_elements = batch_size * output_channels * output_height * output_width;
        
        return ops_per_element * total_elements;
    }
    
    int64_t calculateLinearFlops(const std::vector<int64_t>& input_shape, 
                               const std::vector<int64_t>& weight_shape) {
        int64_t batch_size = input_shape[0];
        int64_t input_features = input_shape[1];
        int64_t output_features = weight_shape[0];
        
        return 2 * batch_size * input_features * output_features;
    }
    
    int64_t calculatePoolFlops(const std::vector<int64_t>& input_shape, 
                              const std::vector<int64_t>& output_shape,
                              int kernel_size) {
        int64_t batch_size = input_shape[0];
        int64_t channels = input_shape[1];
        int64_t output_height = output_shape[2];
        int64_t output_width = output_shape[3];
        
        int64_t ops_per_element = kernel_size * kernel_size;
        
        return batch_size * channels * output_height * output_width * ops_per_element;
    }
    
    int64_t calculateReluFlops(const std::vector<int64_t>& input_shape) {
        int64_t total_elements = 1;
        for (const auto& dim : input_shape) {
            total_elements *= dim;
        }
        return total_elements;
    }
    
    std::vector<int64_t> convOutputShape(const std::vector<int64_t>& input_shape, 
                                         const std::vector<int64_t>& weight_shape,
                                         int stride, int padding, int dilation = 1) {
        std::vector<int64_t> output_shape = input_shape;
        output_shape[1] = weight_shape[0];
        
        for (size_t i = 2; i < input_shape.size(); i++) {
            int dim = input_shape[i];
            int kernel = weight_shape[i];
            output_shape[i] = (dim + 2 * padding - dilation * (kernel - 1) - 1) / stride + 1;
        }
        
        return output_shape;
    }
    
    std::vector<int64_t> poolOutputShape(const std::vector<int64_t>& input_shape, 
                                         int kernel_size, int stride) {
        std::vector<int64_t> output_shape = input_shape;
        
        for (size_t i = 2; i < input_shape.size(); i++) {
            int dim = input_shape[i];
            output_shape[i] = (dim - kernel_size) / stride + 1;
        }
        
        return output_shape;
    }
    
    void addComputation(const std::string& layer_name, 
                        const std::string& op_type,
                        const std::vector<int64_t>& input_shape, 
                        const std::vector<int64_t>& output_shape,
                        const std::vector<int64_t>& weight_shape,
                        int64_t flops) {
        computations.push_back({
            layer_name, 
            input_shape, 
            output_shape, 
            weight_shape, 
            flops,
            op_type
        });
        total_flops += flops;
    }
    
    std::string formatFlops(int64_t flops) {
        if (flops < 1000000) return std::to_string(flops);
        if (flops < 1000000000) return std::to_string(flops / 1000) + " K";
        if (flops < 1000000000000) return std::to_string(flops / 1000000) + " M";
        if (flops < 1000000000000000) return std::to_string(flops / 1000000000) + " G";
        return std::to_string(flops / 1000000000000) + " T";
    }
    
    void printResults() {
        std::cout << std::string(80, '=') << std::endl;
        std::cout << "Computation Requirements for " << model_name << std::endl;
        std::cout << std::string(80, '=') << std::endl;
        
        std::cout << std::left 
                  << std::setw(20) << "Layer" 
                  << std::setw(15) << "Operation" 
                  << std::setw(15) << "FLOPs" 
                  << std::endl;
        std::cout << std::string(80, '-') << std::endl;
        
        for (const auto& comp : computations) {
            std::cout << std::left 
                      << std::setw(20) << comp.layer_name 
                      << std::setw(15) << comp.operation_type
                      << std::setw(15) << formatFlops(comp.flops)
                      << std::endl;
        }
        
        std::cout << std::string(80, '=') << std::endl;
        std::cout << "Total FLOPs: " << formatFlops(total_flops) << std::endl;
        std::cout << std::string(80, '=') << std::endl;
    }

    void buildComputationInformation();
};

void ComputationAnalyzer::buildComputationInformation() {
    std::vector<int64_t> current_shape = {1, 3, 224, 224};
    
    if (!is_modified_model) {        
        // Conv. layers
        const std::vector<std::pair<std::string, std::pair<int, int>>> conv_layers = {
            {"features.0.weight", {4, 2}},
            {"features.3.weight", {1, 2}},
            {"features.6.weight", {1, 1}},
            {"features.8.weight", {1, 1}},
            {"features.10.weight", {1, 1}}
        };
        
        for (size_t i = 0; i < conv_layers.size(); i++) {
            std::vector<int64_t> conv_weight;
            for (const auto& param : module.named_parameters()) {
                if (param.name.find(conv_layers[i].first) != std::string::npos) {
                    const torch::Tensor& tensor = param.value;
                    for (int j = 0; j < tensor.dim(); j++) {
                        conv_weight.push_back(tensor.size(j));
                    }
                    break;
                }
            }
            
            auto conv_output = convOutputShape(current_shape, conv_weight, 
                                             conv_layers[i].second.first, 
                                             conv_layers[i].second.second);
            int64_t conv_flops = calculateConvFlops(current_shape, conv_weight, conv_output);
            
            std::string layer_name = "Conv" + std::to_string(i+1);
            addComputation(layer_name, "Convolution", current_shape, conv_output, conv_weight, conv_flops);
            current_shape = conv_output;
            
            // ReLU
            int64_t relu_flops = calculateReluFlops(current_shape);
            addComputation("ReLU" + std::to_string(i+1), "ReLU", current_shape, current_shape, {}, relu_flops);
            
            // MaxPool after Conv1, Conv2, Conv5
            if (i == 0 || i == 1 || i == 4) {
                auto pool_output = poolOutputShape(current_shape, 3, 2);
                int64_t pool_flops = calculatePoolFlops(current_shape, pool_output, 3);
                
                std::string pool_name = "MaxPool";
                if (i == 0) pool_name += "1";
                else if (i == 1) pool_name += "2";
                else pool_name += "3";
                
                addComputation(pool_name, "MaxPool", current_shape, pool_output, {}, pool_flops);
                current_shape = pool_output;
            }
        }
        
        // Adaptive AvgPool
        std::vector<int64_t> avgpool_output = {current_shape[0], current_shape[1], 6, 6};
        int64_t avg_pool_flops = calculatePoolFlops(current_shape, avgpool_output, 3);
        addComputation("AdaptiveAvgPool", "AvgPool", current_shape, avgpool_output, {}, avg_pool_flops);
        current_shape = avgpool_output;
        
        // Flatten
        std::vector<int64_t> flat_shape = {current_shape[0], current_shape[1] * current_shape[2] * current_shape[3]};
        addComputation("Flatten", "Reshape", current_shape, flat_shape, {}, 0);
        current_shape = flat_shape;
        
        // FC layers
        const std::vector<std::string> fc_layers = {
            "classifier.1.weight",  // FC1
            "classifier.4.weight",  // FC2
            "classifier.6.weight"   // FC3
        };
        
        for (size_t i = 0; i < fc_layers.size(); i++) {
            std::vector<int64_t> fc_weight;
            for (const auto& param : module.named_parameters()) {
                if (param.name.find(fc_layers[i]) != std::string::npos) {
                    const torch::Tensor& tensor = param.value;
                    for (int j = 0; j < tensor.dim(); j++) {
                        fc_weight.push_back(tensor.size(j));
                    }
                    break;
                }
            }
            
            std::vector<int64_t> fc_output = {current_shape[0], fc_weight[0]};
            int64_t fc_flops = calculateLinearFlops(current_shape, fc_weight);
            
            std::string layer_name = "FC" + std::to_string(i+1);
            addComputation(layer_name, "Linear", current_shape, fc_output, fc_weight, fc_flops);
            current_shape = fc_output;
            
            // ReLU and Dropout after FC1 and FC2
            if (i < 2) {
                int64_t relu_flops = calculateReluFlops(current_shape);
                addComputation("ReLU" + std::to_string(i+6), "ReLU", current_shape, current_shape, {}, relu_flops);
                addComputation("Dropout" + std::to_string(i+1), "Dropout", current_shape, current_shape, {}, 0);
            }
        }
    }
    else {
        const std::vector<std::pair<std::string, std::pair<int, int>>> conv_groups = {
            {"features.0", {4, 2}}, 
            {"features.3", {1, 2}},
            {"features.6", {1, 1}},
            {"features.8", {1, 1}},
            {"features.10", {1, 1}}
        };
        
        for (size_t i = 0; i < conv_groups.size(); i++) {
            int64_t total_channels = 0;
            std::vector<int64_t> conv_weight;
            int64_t conv_flops = 0;
            
            for (const auto& param : module.named_parameters()) {
                if (param.name.find(conv_groups[i].first + ".conv1.weight") != std::string::npos ||
                    param.name.find(conv_groups[i].first + ".conv2.weight") != std::string::npos ||
                    param.name.find(conv_groups[i].first + ".conv3.weight") != std::string::npos ||
                    param.name.find(conv_groups[i].first + ".conv4.weight") != std::string::npos) {
                    
                    const torch::Tensor& tensor = param.value;
                    std::vector<int64_t> weight_shape;
                    for (int j = 0; j < tensor.dim(); j++) {
                        weight_shape.push_back(tensor.size(j));
                    }
                    
                    auto output_shape = convOutputShape(current_shape, weight_shape, 
                                                      conv_groups[i].second.first, 
                                                      conv_groups[i].second.second);
                    conv_flops += calculateConvFlops(current_shape, weight_shape, output_shape);
                    
                    total_channels += weight_shape[0];
                    if (conv_weight.empty()) {
                        conv_weight = weight_shape;
                    }
                }
            }
            
            conv_weight[0] = total_channels;
            auto conv_output = convOutputShape(current_shape, conv_weight, 
                                             conv_groups[i].second.first, 
                                             conv_groups[i].second.second);
            
            std::string layer_name = "Conv" + std::to_string(i+1) + "_Combined";
            addComputation(layer_name, "Convolution", current_shape, conv_output, conv_weight, conv_flops);
            current_shape = conv_output;
            
            int64_t relu_flops = calculateReluFlops(current_shape);
            addComputation("ReLU" + std::to_string(i+1), "ReLU", current_shape, current_shape, {}, relu_flops);
            
            // MaxPool after Conv1, Conv2, Conv5
            if (i == 0 || i == 1 || i == 4) {
                auto pool_output = poolOutputShape(current_shape, 3, 2);
                int64_t pool_flops = calculatePoolFlops(current_shape, pool_output, 3);
                
                std::string pool_name = "MaxPool";
                if (i == 0) pool_name += "1";
                else if (i == 1) pool_name += "2";
                else pool_name += "3";
                
                addComputation(pool_name, "MaxPool", current_shape, pool_output, {}, pool_flops);
                current_shape = pool_output;
            }
        }
        
        std::vector<int64_t> flat_shape = {current_shape[0], current_shape[1] * current_shape[2] * current_shape[3]};
        addComputation("Flatten", "Reshape", current_shape, flat_shape, {}, 0);
        current_shape = flat_shape;
        
        const std::vector<std::string> fc_layers = {
            "classifier.1.weight",  // FC1
            "classifier.4.weight",  // FC2
            "classifier.6.weight"   // FC3
        };
        
        for (size_t i = 0; i < fc_layers.size(); i++) {
            std::vector<int64_t> fc_weight;
            for (const auto& param : module.named_parameters()) {
                if (param.name.find(fc_layers[i]) != std::string::npos) {
                    const torch::Tensor& tensor = param.value;
                    for (int j = 0; j < tensor.dim(); j++) {
                        fc_weight.push_back(tensor.size(j));
                    }
                    break;
                }
            }
            
            std::vector<int64_t> fc_output = {current_shape[0], fc_weight[0]};
            int64_t fc_flops = calculateLinearFlops(current_shape, fc_weight);
            
            std::string layer_name = "FC" + std::to_string(i+1);
            addComputation(layer_name, "Linear", current_shape, fc_output, fc_weight, fc_flops);
            current_shape = fc_output;
            
            // ReLU and Dropout after FC1 && FC2
            if (i < 2) {
                int64_t relu_flops = calculateReluFlops(current_shape);
                addComputation("ReLU" + std::to_string(i+6), "ReLU", current_shape, current_shape, {}, relu_flops);
                addComputation("Dropout" + std::to_string(i+1), "Dropout", current_shape, current_shape, {}, 0);
            }
        }
    }
}

int main(int argc, const char* argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <original_model_path> <modified_model_path>" << std::endl;
        return 1;
    }

    std::cout << "\n===== HW 2-4-4: Calculate computation requirements (FLOPs) =====\n" << std::endl;
    
    ComputationAnalyzer original_analyzer(argv[1], "Original AlexNet");
    original_analyzer.analyze();
    std::cout << "\n";
    ComputationAnalyzer modified_analyzer(argv[2], "Modified AlexNet");
    modified_analyzer.analyze();
    
    return 0;
}