#include <torch/script.h>
#include <iostream>
#include <iomanip>
#include <memory>
#include <string>
#include <vector>
#include <map>
#include <unordered_map>
#include <algorithm>

struct ActivationInfo {
    std::string operator_name;
    std::vector<int64_t> output_shape;
    int64_t memory_bytes;
};

class ActivationMemoryAnalyzer {
private:
    torch::jit::script::Module module;
    std::string model_name;
    std::vector<ActivationInfo> activations;
    int64_t total_activation_memory = 0;
    bool is_modified_model;

public:
    ActivationMemoryAnalyzer(const std::string& model_path, const std::string& name): model_name(name) {
        module = torch::jit::load(model_path);
        is_modified_model = false;
        
        // Check if modified
        for (const auto& param : module.named_parameters()) {
            if (param.name.find("features.0.conv1.weight") != std::string::npos) {
                is_modified_model = true;
                break;
            }
        }
    }

    void analyze() {
        activations.clear();
        total_activation_memory = 0;
        
        buildActivationInformation();
        printResults();
    }

private:
    int64_t calculateMemorySize(const std::vector<int64_t>& shape) {
        // Calculate total number of elements
        int64_t num_elements = 1;
        for (const auto& dim : shape) {
            num_elements *= dim;
        }
        
        // Assumw float32
        return num_elements * 4;
    }
    
    std::vector<int64_t> convOutputShape(const std::vector<int64_t>& input_shape, 
                                         const std::vector<int64_t>& weight_shape,
                                         int stride, int padding, int dilation = 1) {
        
        std::vector<int64_t> output_shape = input_shape;
        
        // Set output channels from weight
        output_shape[1] = weight_shape[0];
        
        // Calculate spatial dims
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
        
        // Calculate spatial dims
        for (size_t i = 2; i < input_shape.size(); i++) {
            int dim = input_shape[i];
            output_shape[i] = (dim - kernel_size) / stride + 1;
        }
        
        return output_shape;
    }
    
    void addActivation(const std::string& op_name, const std::vector<int64_t>& shape) {
        int64_t memory = calculateMemorySize(shape);
        activations.push_back({op_name, shape, memory});
        total_activation_memory += memory;
    }
    
    void buildActivationInformation() {
        std::vector<int64_t> current_shape = {1, 3, 224, 224};
        
        addActivation("Input", current_shape);
        
        if (!is_modified_model) {
            
            std::vector<int64_t> conv1_weight;
            for (const auto& param : module.named_parameters()) {
                if (param.name.find("features.0.weight") != std::string::npos) {
                    const torch::Tensor& tensor = param.value;
                    for (int i = 0; i < tensor.dim(); i++) {
                        conv1_weight.push_back(tensor.size(i));
                    }
                    break;
                }
            }
            
            auto conv1_output = convOutputShape(current_shape, conv1_weight, 4, 2);
            addActivation("Conv1", conv1_output);
            current_shape = conv1_output;
            
            addActivation("ReLU1", current_shape);
            
            auto pool1_output = poolOutputShape(current_shape, 3, 2);
            addActivation("MaxPool1", pool1_output);
            current_shape = pool1_output;
            
            std::vector<int64_t> conv2_weight;
            for (const auto& param : module.named_parameters()) {
                if (param.name.find("features.3.weight") != std::string::npos) {
                    const torch::Tensor& tensor = param.value;
                    for (int i = 0; i < tensor.dim(); i++) {
                        conv2_weight.push_back(tensor.size(i));
                    }
                    break;
                }
            }
            
            auto conv2_output = convOutputShape(current_shape, conv2_weight, 1, 2);
            addActivation("Conv2", conv2_output);
            current_shape = conv2_output;
            
            addActivation("ReLU2", current_shape);
            
            auto pool2_output = poolOutputShape(current_shape, 3, 2);
            addActivation("MaxPool2", pool2_output);
            current_shape = pool2_output;
            
            std::vector<int64_t> conv3_weight;
            for (const auto& param : module.named_parameters()) {
                if (param.name.find("features.6.weight") != std::string::npos) {
                    const torch::Tensor& tensor = param.value;
                    for (int i = 0; i < tensor.dim(); i++) {
                        conv3_weight.push_back(tensor.size(i));
                    }
                    break;
                }
            }
            
            auto conv3_output = convOutputShape(current_shape, conv3_weight, 1, 1);
            addActivation("Conv3", conv3_output);
            current_shape = conv3_output;
            
            addActivation("ReLU3", current_shape);
            
            std::vector<int64_t> conv4_weight;
            for (const auto& param : module.named_parameters()) {
                if (param.name.find("features.8.weight") != std::string::npos) {
                    const torch::Tensor& tensor = param.value;
                    for (int i = 0; i < tensor.dim(); i++) {
                        conv4_weight.push_back(tensor.size(i));
                    }
                    break;
                }
            }
            
            auto conv4_output = convOutputShape(current_shape, conv4_weight, 1, 1);
            addActivation("Conv4", conv4_output);
            current_shape = conv4_output;
            
            addActivation("ReLU4", current_shape);
            
            std::vector<int64_t> conv5_weight;
            for (const auto& param : module.named_parameters()) {
                if (param.name.find("features.10.weight") != std::string::npos) {
                    const torch::Tensor& tensor = param.value;
                    for (int i = 0; i < tensor.dim(); i++) {
                        conv5_weight.push_back(tensor.size(i));
                    }
                    break;
                }
            }
            
            auto conv5_output = convOutputShape(current_shape, conv5_weight, 1, 1);
            addActivation("Conv5", conv5_output);
            current_shape = conv5_output;
            
            addActivation("ReLU5", current_shape);
            
            auto pool3_output = poolOutputShape(current_shape, 3, 2);
            addActivation("MaxPool3", pool3_output);
            current_shape = pool3_output;
            
            std::vector<int64_t> avgpool_output = {current_shape[0], current_shape[1], 6, 6};
            addActivation("AdaptiveAvgPool", avgpool_output);
            current_shape = avgpool_output;
            
            std::vector<int64_t> flat_shape = {current_shape[0], current_shape[1] * current_shape[2] * current_shape[3]};
            addActivation("Flatten", flat_shape);
            current_shape = flat_shape;
            
            std::vector<int64_t> fc1_output = {current_shape[0], 4096};
            addActivation("FC1", fc1_output);
            current_shape = fc1_output;
            
            addActivation("ReLU6", current_shape);
            
            addActivation("Dropout1", current_shape);
            
            std::vector<int64_t> fc2_output = {current_shape[0], 4096};
            addActivation("FC2", fc2_output);
            current_shape = fc2_output;
            
            addActivation("ReLU7", current_shape);
            
            addActivation("Dropout2", current_shape);
            
            std::vector<int64_t> fc3_output = {current_shape[0], 1000};
            addActivation("FC3", fc3_output);
            current_shape = fc3_output;
            
            addActivation("Output", current_shape);
        }
        else {
            
            int64_t total_channels = 0;
            std::vector<int64_t> conv1_weight;
            
            for (const auto& param : module.named_parameters()) {
                if (param.name.find("features.0.conv1.weight") != std::string::npos ||
                    param.name.find("features.0.conv2.weight") != std::string::npos ||
                    param.name.find("features.0.conv3.weight") != std::string::npos ||
                    param.name.find("features.0.conv4.weight") != std::string::npos) {
                    const torch::Tensor& tensor = param.value;
                    total_channels += tensor.size(0);
                    if (conv1_weight.empty()) {
                        for (int i = 0; i < tensor.dim(); i++) {
                            conv1_weight.push_back(tensor.size(i));
                        }
                    }
                }
            }
            
            conv1_weight[0] = total_channels;
            auto conv1_output = convOutputShape(current_shape, conv1_weight, 4, 2);
            addActivation("Conv1_Combined", conv1_output);
            current_shape = conv1_output;
            
            addActivation("ReLU1", current_shape);
            
            auto pool1_output = poolOutputShape(current_shape, 3, 2);
            addActivation("MaxPool1", pool1_output);
            current_shape = pool1_output;
            
            total_channels = 0;
            std::vector<int64_t> conv2_weight;
            
            for (const auto& param : module.named_parameters()) {
                if (param.name.find("features.3.conv1.weight") != std::string::npos ||
                    param.name.find("features.3.conv2.weight") != std::string::npos ||
                    param.name.find("features.3.conv3.weight") != std::string::npos ||
                    param.name.find("features.3.conv4.weight") != std::string::npos) {
                    const torch::Tensor& tensor = param.value;
                    total_channels += tensor.size(0);
                    if (conv2_weight.empty()) {
                        for (int i = 0; i < tensor.dim(); i++) {
                            conv2_weight.push_back(tensor.size(i));
                        }
                    }
                }
            }
            
            conv2_weight[0] = total_channels;
            auto conv2_output = convOutputShape(current_shape, conv2_weight, 1, 2);
            addActivation("Conv2_Combined", conv2_output);
            current_shape = conv2_output;
            
            addActivation("ReLU2", current_shape);
            
            auto pool2_output = poolOutputShape(current_shape, 3, 2);
            addActivation("MaxPool2", pool2_output);
            current_shape = pool2_output;
            
            total_channels = 0;
            std::vector<int64_t> conv3_weight;
            
            for (const auto& param : module.named_parameters()) {
                if (param.name.find("features.6.conv1.weight") != std::string::npos ||
                    param.name.find("features.6.conv2.weight") != std::string::npos ||
                    param.name.find("features.6.conv3.weight") != std::string::npos ||
                    param.name.find("features.6.conv4.weight") != std::string::npos) {
                    const torch::Tensor& tensor = param.value;
                    total_channels += tensor.size(0);
                    if (conv3_weight.empty()) {
                        for (int i = 0; i < tensor.dim(); i++) {
                            conv3_weight.push_back(tensor.size(i));
                        }
                    }
                }
            }
            
            conv3_weight[0] = total_channels;
            auto conv3_output = convOutputShape(current_shape, conv3_weight, 1, 1);
            addActivation("Conv3_Combined", conv3_output);
            current_shape = conv3_output;
            
            addActivation("ReLU3", current_shape);
            
            total_channels = 0;
            std::vector<int64_t> conv4_weight;
            
            for (const auto& param : module.named_parameters()) {
                if (param.name.find("features.8.conv1.weight") != std::string::npos ||
                    param.name.find("features.8.conv2.weight") != std::string::npos ||
                    param.name.find("features.8.conv3.weight") != std::string::npos ||
                    param.name.find("features.8.conv4.weight") != std::string::npos) {
                    const torch::Tensor& tensor = param.value;
                    total_channels += tensor.size(0);
                    if (conv4_weight.empty()) {
                        for (int i = 0; i < tensor.dim(); i++) {
                            conv4_weight.push_back(tensor.size(i));
                        }
                    }
                }
            }
            
            conv4_weight[0] = total_channels;
            auto conv4_output = convOutputShape(current_shape, conv4_weight, 1, 1);
            addActivation("Conv4_Combined", conv4_output);
            current_shape = conv4_output;
            
            addActivation("ReLU4", current_shape);
            
            total_channels = 0;
            std::vector<int64_t> conv5_weight;
            
            for (const auto& param : module.named_parameters()) {
                if (param.name.find("features.10.conv1.weight") != std::string::npos ||
                    param.name.find("features.10.conv2.weight") != std::string::npos ||
                    param.name.find("features.10.conv3.weight") != std::string::npos ||
                    param.name.find("features.10.conv4.weight") != std::string::npos) {
                    const torch::Tensor& tensor = param.value;
                    total_channels += tensor.size(0);
                    if (conv5_weight.empty()) {
                        for (int i = 0; i < tensor.dim(); i++) {
                            conv5_weight.push_back(tensor.size(i));
                        }
                    }
                }
            }
            
            conv5_weight[0] = total_channels;
            auto conv5_output = convOutputShape(current_shape, conv5_weight, 1, 1);
            addActivation("Conv5_Combined", conv5_output);
            current_shape = conv5_output;
            
            addActivation("ReLU5", current_shape);
            
            auto pool3_output = poolOutputShape(current_shape, 3, 2);
            addActivation("MaxPool3", pool3_output);
            current_shape = pool3_output;
            
            std::vector<int64_t> flat_shape = {current_shape[0], current_shape[1] * current_shape[2] * current_shape[3]};
            addActivation("Flatten", flat_shape);
            current_shape = flat_shape;
            
            std::vector<int64_t> fc1_output = {current_shape[0], 4096};
            addActivation("FC1", fc1_output);
            current_shape = fc1_output;
            
            addActivation("ReLU6", current_shape);
            
            addActivation("Dropout1", current_shape);
            
            std::vector<int64_t> fc2_output = {current_shape[0], 4096};
            addActivation("FC2", fc2_output);
            current_shape = fc2_output;
            
            addActivation("ReLU7", current_shape);
            
            addActivation("Dropout2", current_shape);
            
            std::vector<int64_t> fc3_output = {current_shape[0], 1000};
            addActivation("FC3", fc3_output);
            current_shape = fc3_output;
            
            addActivation("Output", current_shape);
        }
    }
    
    std::string shapeToString(const std::vector<int64_t>& shape) {
        std::stringstream ss;
        ss << "[";
        for (size_t i = 0; i < shape.size(); i++) {
            ss << shape[i];
            if (i < shape.size() - 1) ss << ",";
        }
        ss << "]";
        return ss.str();
    }
    
    std::string formatMemorySize(int64_t bytes) {
        if (bytes < 1024) return std::to_string(bytes) + " B";
        if (bytes < 1024 * 1024) return std::to_string(bytes / 1024) + " KB";
        if (bytes < 1024 * 1024 * 1024) return std::to_string(bytes / (1024 * 1024)) + " MB";
        return std::to_string(bytes / (1024 * 1024 * 1024)) + " GB";
    }
    
    std::string formatMemoryKB(int64_t bytes) {
        return std::to_string(bytes / 1024) + " KB";
    }
    
    void printResults() {
        std::cout << std::string(80, '=') << std::endl;
        std::cout << "Activation Memory Analysis for " << model_name << std::endl;
        std::cout << std::string(80, '=') << std::endl;
        
        std::cout << std::left 
                  << std::setw(20) << "Layer/Activation" 
                  << std::setw(20) << "Output Shape" 
                  << std::setw(15) << "Memory" 
                  << std::setw(15) << "Cumulative" 
                  << std::endl;
        std::cout << std::string(80, '-') << std::endl;
        
        int64_t cumulative_memory = 0;
        
        for (const auto& activation : activations) {
            cumulative_memory += activation.memory_bytes;
            
            std::cout << std::left 
                      << std::setw(20) << activation.operator_name 
                      << std::setw(20) << shapeToString(activation.output_shape)
                      << std::setw(15) << formatMemorySize(activation.memory_bytes)
                      << std::setw(15) << formatMemoryKB(cumulative_memory)
                      << std::endl;
        }
        
        std::cout << std::string(80, '=') << std::endl;
        std::cout << "Peak Activation Memory: " << formatMemoryKB(total_activation_memory) << std::endl;
        std::cout << std::string(80, '=') << std::endl;
    }
};

int main(int argc, const char* argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <original_model_path> <modified_model_path>" << std::endl;
        return 1;
    }
    
    std::cout << "\n===== HW 2-4-3: Calculate memory requirements for storing activations =====\n" << std::endl;
    
    ActivationMemoryAnalyzer original_analyzer(argv[1], "Original AlexNet");
    original_analyzer.analyze();
    
    std::cout << "\n";
    
    ActivationMemoryAnalyzer modified_analyzer(argv[2], "Modified AlexNet");
    modified_analyzer.analyze();
    
    return 0;
}