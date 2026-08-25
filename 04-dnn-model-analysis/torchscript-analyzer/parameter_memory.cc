#include <torch/script.h>
#include <torch/csrc/jit/api/module.h>
#include <iostream>
#include <iomanip>
#include <memory>
#include <string>
#include <vector>
#include <cstdint>
#include <unordered_set>

class ModelAnalyzer {
private:
    torch::jit::script::Module module;
    std::string model_name;
    
    struct ParameterInfo {
        std::string name;
        std::vector<int64_t> shape;
        int64_t num_elements;
        int64_t memory_bytes;
    };
    
    std::vector<ParameterInfo> parameters_info;
    int64_t total_parameters = 0;
    int64_t total_memory_bytes = 0;
    std::unordered_set<std::string> processed_params;
    
public:
    ModelAnalyzer(const std::string& model_path, const std::string& name) : model_name(name) {
        module = torch::jit::load(model_path);
    }
    
    void analyzeParameters() {
        parameters_info.clear();
        total_parameters = 0;
        total_memory_bytes = 0;
        processed_params.clear();
        
        analyzeModuleParameters("", module);
        printParametersSummary();
    }
    
private:
    void analyzeModuleParameters(const std::string& prefix, const torch::jit::script::Module& m) {
        for (const auto& param_pair : m.named_parameters()) {
            const std::string& name = prefix.empty() ? param_pair.name : prefix + "." + param_pair.name;
            
            // Skip if processed
            if (processed_params.find(name) != processed_params.end()) {
                continue;
            }
            processed_params.insert(name);
            
            const torch::Tensor& tensor = param_pair.value;
            // Calculate elements num in tensor
            int64_t num_elements = 1;
            std::vector<int64_t> shape;
            for (int i = 0; i < tensor.dim(); i++) {
                num_elements *= tensor.size(i);
                shape.push_back(tensor.size(i));
            }
            // Float32 = 4 bytes
            int64_t memory_bytes = num_elements * 4; 
            // Store
            parameters_info.push_back({name, shape, num_elements, memory_bytes});
            // Update
            total_parameters += num_elements;
            total_memory_bytes += memory_bytes;
        }
        
        // Child
        for (const auto& child : m.named_children()) {
            const std::string& child_prefix = prefix.empty() ? child.name : prefix + "." + child.name;
            analyzeModuleParameters(child_prefix, child.value);
        }
    }
    
    void printParametersSummary() {
        std::cout << std::string(90, '=') << std::endl;
        std::cout << " Model Parameters' Summary of " << model_name << std::endl;
        std::cout << std::string(90, '=') << std::endl;

        // Print header
        std::cout << std::left 
                  << std::setw(30) << "Parameter Name" 
                  << std::setw(20) << "Shape" 
                  << std::setw(12) << "Elements" 
                  << std::setw(12) << "Memory" 
                  << std::endl;
        std::cout << std::string(90, '=') << std::endl;
        
        // Print parameters
        for (const auto& param : parameters_info) {
            // shape
            std::string shape_str = "[";
            for (size_t i = 0; i < param.shape.size(); i++) {
                shape_str += std::to_string(param.shape[i]);
                if (i < param.shape.size() - 1) shape_str += ", ";
            }
            shape_str += "]";
            
            // Update: Formatting!!!
            std::cout << std::left 
                      << std::setw(30) << param.name 
                      << std::setw(20) << shape_str
                      << std::setw(12) << param.num_elements
                      << std::setw(12) << param.memory_bytes
                      << std::endl;
        }
        
        // Print summary
        std::cout << std::string(90, '=') << std::endl;
        std::cout << "Total Parameters: " << total_parameters << std::endl;
        std::cout << "Total Memory: " << total_memory_bytes << " bytes" << std::endl;
    }
};

int main(int argc, const char* argv[]) {
    if (argc != 3) {
        return 1;
    }
    
    // HW 2-4-1: Calculate memory requirements for storing model weights
    std::cout << "\n===== HW 2-4-1: Calculate memory requirements for storing model weights =====\n";
    
    ModelAnalyzer original_alexnet(argv[1], "Original AlexNet");    
    original_alexnet.analyzeParameters();
    
    ModelAnalyzer modified_alexnet(argv[2], "Modified AlexNet");
    modified_alexnet.analyzeParameters();
            
    return 0;
}