#include <torch/script.h>
#include <iostream>
#include <iomanip>
#include <memory>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <unordered_set>
#include <unordered_map>
#include <algorithm>

struct OperatorInfo {
    std::string name;
    std::vector<int64_t> input_shape;
    std::vector<int64_t> output_shape;
};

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

class AlexNetShapeAnalyzer {
private:
    torch::jit::script::Module module;
    std::string model_name;
    std::vector<OperatorInfo> operators;
    std::map<std::string, std::vector<int64_t>> param_shapes;
    bool is_modified_model;

public:
    AlexNetShapeAnalyzer(const std::string& model_path, const std::string& name): model_name(name) {
        module = torch::jit::load(model_path);
        is_modified_model = false;
    
        extractParameterShapes();
        
        for (const auto& [name, shape] : param_shapes) {
            if (name.find("features.0.conv1.weight") != std::string::npos) {
                is_modified_model = true;
                break;
            }
        }

    }

    void analyze() {
        operators.clear();
        
        buildShapeInformation();
        printResults();
    }

private:
    void extractParameterShapes() {
        for (const auto& param : module.named_parameters()) {
            std::string name = param.name;
            torch::Tensor tensor = param.value;
            
            std::vector<int64_t> shape;
            for (int64_t i = 0; i < tensor.dim(); i++) {
                shape.push_back(tensor.size(i));
            }
            
            param_shapes[name] = shape;
        }
    }
    
    std::vector<int64_t> convOutputShape(const std::vector<int64_t>& input_shape, 
                                         const std::vector<int64_t>& weight_shape,
                                         int stride, int padding, int dilation = 1) {
        
        std::vector<int64_t> output_shape = input_shape;
        
        // ? Set output channels from weight ?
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
        
        std::vector<int64_t> output_shape = input_shape; // Start with input shape
        
        // Calculate spatial dims
        for (size_t i = 2; i < input_shape.size(); i++) {
            int dim = input_shape[i];
            output_shape[i] = (dim - kernel_size) / stride + 1;
        }
        
        return output_shape;
    }
    
    std::vector<int64_t> determineAdaptivePoolOutputShape(const std::vector<int64_t>& input_shape) {
        std::vector<int64_t> output_shape = input_shape;
        
        std::vector<int64_t> fc1_weight;
        for (const auto& [name, shape] : param_shapes) {
            if (name.find("classifier.1.weight") != std::string::npos) {
                fc1_weight = shape;
                break;
            }
        }
        
        if (!fc1_weight.empty()) {
            // The FC input dimension (flattened) should be fc1_weight[1]
            int64_t flattened_dim = fc1_weight[1];
            
            // The channels remain the same
            int64_t channels = input_shape[1];
            
            // Determine the spatial dims needed to get the correct flattened size
            // For AlexNet, we know it's a square output, so we take the square root
            int64_t spatial_dim = static_cast<int64_t>(std::sqrt(flattened_dim / channels));
            
            // Set the spatial dims
            output_shape[2] = spatial_dim;
            output_shape[3] = spatial_dim;
        }
        
        return output_shape;
    }
    
    // Use parameter shapes to build the model's operator shape information
    void buildShapeInformation() {
        // Initial tensor is the image input
        std::vector<int64_t> current_shape = {1, 3, 224, 224};
        
        // Original AlexNet
        if (!is_modified_model) {
            // 1st Conv. Layer - 11x11 stride 4, padding 2
            std::vector<int64_t> conv1_weight;
            for (const auto& [name, shape] : param_shapes) {
                if (name.find("features.0.weight") != std::string::npos) {
                    conv1_weight = shape;
                    break;
                }
            }
            
            auto conv1_output = convOutputShape(current_shape, conv1_weight, 4, 2);
            addOperator("aten::_convolution", current_shape, conv1_output);
            current_shape = conv1_output;
            
            // 1st Max Pooling Layer - 3x3 stride 2
            auto pool1_output = poolOutputShape(current_shape, 3, 2);
            addOperator("aten::max_pool2d", current_shape, pool1_output);
            current_shape = pool1_output;
            
            // 2nd Conv. Layer - 5x5 padding 2
            std::vector<int64_t> conv2_weight;
            for (const auto& [name, shape] : param_shapes) {
                if (name.find("features.3.weight") != std::string::npos) {
                    conv2_weight = shape;
                    break;
                }
            }
            
            auto conv2_output = convOutputShape(current_shape, conv2_weight, 1, 2);
            addOperator("aten::_convolution", current_shape, conv2_output);
            current_shape = conv2_output;
            
            // 2nd Max Pooling Layer
            auto pool2_output = poolOutputShape(current_shape, 3, 2);
            addOperator("aten::max_pool2d", current_shape, pool2_output);
            current_shape = pool2_output;
            
            // 3rd Conv. Layer - 3x3 padding 1
            std::vector<int64_t> conv3_weight;
            for (const auto& [name, shape] : param_shapes) {
                if (name.find("features.6.weight") != std::string::npos) {
                    conv3_weight = shape;
                    break;
                }
            }
            
            auto conv3_output = convOutputShape(current_shape, conv3_weight, 1, 1);
            addOperator("aten::_convolution", current_shape, conv3_output);
            current_shape = conv3_output;
            
            // 4th Conv. Layer
            std::vector<int64_t> conv4_weight;
            for (const auto& [name, shape] : param_shapes) {
                if (name.find("features.8.weight") != std::string::npos) {
                    conv4_weight = shape;
                    break;
                }
            }
            
            auto conv4_output = convOutputShape(current_shape, conv4_weight, 1, 1);
            addOperator("aten::_convolution", current_shape, conv4_output);
            current_shape = conv4_output;
            
            // 5th Conv. Layer
            std::vector<int64_t> conv5_weight;
            for (const auto& [name, shape] : param_shapes) {
                if (name.find("features.10.weight") != std::string::npos) {
                    conv5_weight = shape;
                    break;
                }
            }
            
            auto conv5_output = convOutputShape(current_shape, conv5_weight, 1, 1);
            addOperator("aten::_convolution", current_shape, conv5_output);
            current_shape = conv5_output;
            
            // 3rd Max Pooling Layer
            auto pool3_output = poolOutputShape(current_shape, 3, 2);
            addOperator("aten::max_pool2d", current_shape, pool3_output);
            current_shape = pool3_output;
            
            // Adaptive Average Pooling
            auto avg_pool_output = determineAdaptivePoolOutputShape(current_shape);
            addOperator("aten::adaptive_avg_pool2d", current_shape, avg_pool_output);
            current_shape = avg_pool_output;
            
            // Flatten
            std::vector<int64_t> flat_shape = {current_shape[0], current_shape[1] * current_shape[2] * current_shape[3]};
            addOperator("aten::flatten", current_shape, flat_shape);
            current_shape = flat_shape;
            
            // 1st Fully Connected Layer
            std::vector<int64_t> fc1_weight;
            for (const auto& [name, shape] : param_shapes) {
                if (name.find("classifier.1.weight") != std::string::npos) {
                    fc1_weight = shape;
                    break;
                }
            }
            
            std::vector<int64_t> fc1_output = {current_shape[0], fc1_weight[0]};
            addOperator("aten::linear", current_shape, fc1_output);
            current_shape = fc1_output;
            
            // 1st Dropout
            addOperator("aten::dropout", current_shape, current_shape);
            
            // 2nd Fully Connected Layer
            std::vector<int64_t> fc2_weight;
            for (const auto& [name, shape] : param_shapes) {
                if (name.find("classifier.4.weight") != std::string::npos) {
                    fc2_weight = shape;
                    break;
                }
            }
            
            std::vector<int64_t> fc2_output = {current_shape[0], fc2_weight[0]};
            addOperator("aten::linear", current_shape, fc2_output);
            current_shape = fc2_output;
            
            // 2nd Dropout
            addOperator("aten::dropout", current_shape, current_shape);
            
            // 3rd Fully Connected Layer
            std::vector<int64_t> fc3_weight;
            for (const auto& [name, shape] : param_shapes) {
                if (name.find("classifier.6.weight") != std::string::npos) {
                    fc3_weight = shape;
                    break;
                }
            }
            
            std::vector<int64_t> fc3_output = {current_shape[0], fc3_weight[0]};
            addOperator("aten::linear", current_shape, fc3_output);
        }
        else {
            // Modified AlexNet
            // 1st Conv. Layer (combined 4 convs)
            int64_t total_channels = 0;
            std::vector<int64_t> conv1_weight;
            
            for (const auto& [name, shape] : param_shapes) {
                if (name.find("features.0.conv1.weight") != std::string::npos ||
                    name.find("features.0.conv2.weight") != std::string::npos ||
                    name.find("features.0.conv3.weight") != std::string::npos ||
                    name.find("features.0.conv4.weight") != std::string::npos) {
                    total_channels += shape[0]; // output channels
                    conv1_weight = shape; // kernel size
                }
            }
            
            conv1_weight[0] = total_channels;
            auto conv1_output = convOutputShape(current_shape, conv1_weight, 4, 2);
            addOperator("aten::_convolution", current_shape, conv1_output);
            current_shape = conv1_output;
            
            // 1st Max Pooling Layer
            auto pool1_output = poolOutputShape(current_shape, 3, 2);
            addOperator("aten::max_pool2d", current_shape, pool1_output);
            current_shape = pool1_output;
            
            // 2nd Conv. Layer
            total_channels = 0;
            std::vector<int64_t> conv2_weight;
            
            for (const auto& [name, shape] : param_shapes) {
                if (name.find("features.3.conv1.weight") != std::string::npos ||
                    name.find("features.3.conv2.weight") != std::string::npos ||
                    name.find("features.3.conv3.weight") != std::string::npos ||
                    name.find("features.3.conv4.weight") != std::string::npos) {
                    total_channels += shape[0];
                    conv2_weight = shape;
                }
            }
            
            conv2_weight[0] = total_channels;
            auto conv2_output = convOutputShape(current_shape, conv2_weight, 1, 2);
            addOperator("aten::_convolution", current_shape, conv2_output);
            current_shape = conv2_output;
            
            // 2nd Max Pooling Layer
            auto pool2_output = poolOutputShape(current_shape, 3, 2);
            addOperator("aten::max_pool2d", current_shape, pool2_output);
            current_shape = pool2_output;
            
            // 3rd Conv. Layer
            total_channels = 0;
            std::vector<int64_t> conv3_weight;
            
            for (const auto& [name, shape] : param_shapes) {
                if (name.find("features.6.conv1.weight") != std::string::npos ||
                    name.find("features.6.conv2.weight") != std::string::npos ||
                    name.find("features.6.conv3.weight") != std::string::npos ||
                    name.find("features.6.conv4.weight") != std::string::npos) {
                    total_channels += shape[0];
                    conv3_weight = shape;
                }
            }
            
            conv3_weight[0] = total_channels;
            auto conv3_output = convOutputShape(current_shape, conv3_weight, 1, 1);
            addOperator("aten::_convolution", current_shape, conv3_output);
            current_shape = conv3_output;
            
            // 4th Conv. Layer
            total_channels = 0;
            std::vector<int64_t> conv4_weight;
            
            for (const auto& [name, shape] : param_shapes) {
                if (name.find("features.8.conv1.weight") != std::string::npos ||
                    name.find("features.8.conv2.weight") != std::string::npos ||
                    name.find("features.8.conv3.weight") != std::string::npos ||
                    name.find("features.8.conv4.weight") != std::string::npos) {
                    total_channels += shape[0];
                    conv4_weight = shape;
                }
            }
            
            conv4_weight[0] = total_channels;
            auto conv4_output = convOutputShape(current_shape, conv4_weight, 1, 1);
            addOperator("aten::_convolution", current_shape, conv4_output);
            current_shape = conv4_output;
            
            // 5th Conv. Layer
            total_channels = 0;
            std::vector<int64_t> conv5_weight;
            
            for (const auto& [name, shape] : param_shapes) {
                if (name.find("features.10.conv1.weight") != std::string::npos ||
                    name.find("features.10.conv2.weight") != std::string::npos ||
                    name.find("features.10.conv3.weight") != std::string::npos ||
                    name.find("features.10.conv4.weight") != std::string::npos) {
                    total_channels += shape[0];
                    conv5_weight = shape;
                }
            }
            
            conv5_weight[0] = total_channels;
            auto conv5_output = convOutputShape(current_shape, conv5_weight, 1, 1);
            addOperator("aten::_convolution", current_shape, conv5_output);
            current_shape = conv5_output;
            
            // 3rd Max Pooling Layer
            auto pool3_output = poolOutputShape(current_shape, 3, 2);
            addOperator("aten::max_pool2d", current_shape, pool3_output);
            current_shape = pool3_output;
            
            // Flatten
            std::vector<int64_t> flat_shape = {current_shape[0], current_shape[1] * current_shape[2] * current_shape[3]};
            addOperator("aten::flatten", current_shape, flat_shape);
            current_shape = flat_shape;
            
            // FC layer
            std::vector<int64_t> fc1_weight;
            for (const auto& [name, shape] : param_shapes) {
                if (name.find("classifier.1.weight") != std::string::npos) {
                    fc1_weight = shape;
                    break;
                }
            }
            
            std::vector<int64_t> fc1_output = {current_shape[0], fc1_weight[0]};
            addOperator("aten::linear", current_shape, fc1_output);
            current_shape = fc1_output;
            
            // 1st Dropout
            addOperator("aten::dropout", current_shape, current_shape);
            
            // 2nd Fully Connected Layer
            std::vector<int64_t> fc2_weight;
            for (const auto& [name, shape] : param_shapes) {
                if (name.find("classifier.4.weight") != std::string::npos) {
                    fc2_weight = shape;
                    break;
                }
            }
            
            std::vector<int64_t> fc2_output = {current_shape[0], fc2_weight[0]};
            addOperator("aten::linear", current_shape, fc2_output);
            current_shape = fc2_output;
            
            // 2nd Dropout
            addOperator("aten::dropout", current_shape, current_shape);
            
            // 3rd Fully Connected Layer
            std::vector<int64_t> fc3_weight;
            for (const auto& [name, shape] : param_shapes) {
                if (name.find("classifier.6.weight") != std::string::npos) {
                    fc3_weight = shape;
                    break;
                }
            }
            
            std::vector<int64_t> fc3_output = {current_shape[0], fc3_weight[0]};
            addOperator("aten::linear", current_shape, fc3_output);
        }
    }
    
    void addOperator(const std::string& name, const std::vector<int64_t>& input_shape, const std::vector<int64_t>& output_shape) {
        OperatorInfo op;
        op.name = name;
        op.input_shape = input_shape;
        op.output_shape = output_shape;
        operators.push_back(op);
    }
    
    void printResults() {
        std::cout << std::string(80, '=') << std::endl;
        std::cout << "AI-Level Operators with Tensor Shapes for " << model_name << std::endl;
        std::cout << std::string(80, '=') << std::endl;
        
        std::cout << std::left 
                  << std::setw(25) << "Operator" 
                  << std::setw(25) << "Input Tensor" 
                  << std::setw(25) << "Output Tensor" 
                  << std::endl;
        std::cout << std::string(80, '-') << std::endl;
        
        std::map<std::string, std::set<std::pair<std::string, std::string>>> unique_ops;
        
        for (const auto& op : operators) {
            unique_ops[op.name].insert({
                shapeToString(op.input_shape),
                shapeToString(op.output_shape)
            });
        }
        
        for (const auto& [op_name, shapes] : unique_ops) {
            std::vector<std::pair<std::string, std::string>> shape_pairs(shapes.begin(), shapes.end());
            std::sort(shape_pairs.begin(), shape_pairs.end());
            
            for (size_t i = 0; i < shape_pairs.size(); i++) {
                std::string display_name = op_name;
                if (shape_pairs.size() > 1) {
                    display_name += " (" + std::to_string(i+1) + ")";
                }
                
                std::cout << std::left 
                          << std::setw(25) << display_name
                          << std::setw(25) << shape_pairs[i].first
                          << std::setw(25) << shape_pairs[i].second
                          << std::endl;
            }
        }
        
        std::cout << std::string(80, '=') << std::endl;
        std::cout << "Total unique AI-level operators: " << unique_ops.size() << std::endl;
        std::cout << "Total operator instances: " << operators.size() << std::endl;
    }
};

int main(int argc, const char* argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <original_model_path> <modified_model_path>" << std::endl;
        return 1;
    }
    std::cout << "\n===== HW 2-4-2: Export list of operators with input/output tensor shapes =====\n" << std::endl;
    
    AlexNetShapeAnalyzer original_analyzer(argv[1], "Original AlexNet");
    original_analyzer.analyze();
    std::cout << "\n";
    AlexNetShapeAnalyzer modified_analyzer(argv[2], "Modified AlexNet");
    modified_analyzer.analyze();

    return 0;
}