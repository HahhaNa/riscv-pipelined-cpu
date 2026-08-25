import torch
import torch.onnx
from efficientnet_pytorch import EfficientNet
from onnx import helper, shape_inference, load, save, utils

# Specify which model to use
model_name = 'efficientnet-b1'
image_size = EfficientNet.get_image_size(model_name)
print('Image size: ', image_size)

# Load model
model = EfficientNet.from_pretrained(model_name)
model.set_swish(memory_efficient=False)
model.eval()
print('Model image size: ', model._global_params.image_size)

# Dummy input for ONNX
dummy_input = torch.randn(10, 3, 224, 224)

# Export the PyTorch model to ONNX
onnx_model_path = "efficientnet-b1.onnx"
torch.onnx.export(model, dummy_input, onnx_model_path, verbose=False)
print(f"ONNX model exported to {onnx_model_path}")

# Apply shape inference on the ONNX model
onnx_model = load(onnx_model_path)  # Load the ONNX model
inferred_model = shape_inference.infer_shapes(onnx_model)  # Perform shape inference

# Save the shape-inferred ONNX model
inferred_model_path = "efficientnet-b1-inferred.onnx"
save(inferred_model, inferred_model_path)
print(f"Shape-inferred model saved to {inferred_model_path}")

# Extracting Sub-model with Input/Output Tensor Names
input_names = ["/_conv_stem/static_padding/Constant_output_0", "input.1"]
output_names = ["/_swish/Mul_output_0"]
subgraph_path = "efficientnet-b1-subgraph.onnx"

# Extract subgraph using ONNX utilities
utils.extract_model(inferred_model_path, subgraph_path, input_names, output_names)
print(f"Subgraph extracted and saved to {subgraph_path}")

