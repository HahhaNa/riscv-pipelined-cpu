import sys

import onnx
from onnx import shape_inference

# Shape inference fills in graph.value_info, which is where the intermediate
# tensor shapes printed below come from.
model_path = sys.argv[1] if len(sys.argv) > 1 else "lenet.onnx"
onnx_model = shape_inference.infer_shapes(onnx.load(model_path))

# print out the attributes ranges
def get_tensor_shape(tensor_name):
    # Check input tensors
    for input_tensor in onnx_model.graph.input:
        if input_tensor.name == tensor_name:
            dims = []
            for dim in input_tensor.type.tensor_type.shape.dim:
                if dim.dim_param:
                    dims.append(dim.dim_param)
                else:
                    dims.append(dim.dim_value)
            return dims
    
    # Check value_info tensors
    for info in onnx_model.graph.value_info:
        if info.name == tensor_name:
            dims = []
            for dim in info.type.tensor_type.shape.dim:
                if dim.dim_param:
                    dims.append(dim.dim_param)
                else:
                    dims.append(dim.dim_value)
            return dims
    
    # Check initializers
    for init in onnx_model.graph.initializer:
        if init.name == tensor_name:
            return list(init.dims)
    
    return None

for i in onnx_model.graph.node:
    # Focus primarily on Conv layers as specified
    if i.op_type == 'Conv':
        print(f"Conv Layer: {i.name}")
        
        kernel_shape = None
        strides = None
        dilations = None
        pads = None
        group = None
        
        for attr in i.attribute:
            if attr.name == 'kernel_shape':
                kernel_shape = list(attr.ints)
            elif attr.name == 'strides':
                strides = list(attr.ints)
            elif attr.name == 'dilations':
                dilations = list(attr.ints)
            elif attr.name == 'pads':
                pads = list(attr.ints)
            elif attr.name == 'group':
                group = attr.i
        
        # Get input feature tensor shape
        input_shape = get_tensor_shape(i.input[0])
        input_info = "Unknown"
        if input_shape and len(input_shape) >= 4:
            batch_size = input_shape[0]
            in_channels = input_shape[1]
            in_height = input_shape[2]
            in_width = input_shape[3]
            input_info = f"Batch: {batch_size}, Channels: {in_channels}, Height: {in_height}, Width: {in_width}"
        
        # Get weight tensor shape
        weight_shape = get_tensor_shape(i.input[1])
        weight_info = "Unknown"
        if weight_shape and len(weight_shape) >= 4:
            out_channels = weight_shape[0]
            weight_channels = weight_shape[1]
            weight_info = f"Out Channels: {out_channels}, Weight Channels: {weight_channels}"
        
        # Print essential attributes
        print(f"  Input: {input_info}")
        print(f"  Weight: {weight_info}")
        print(f"  Kernel Size: {kernel_shape}")
        print(f"  Strides: {strides}")
        print(f"  Dilations: {dilations}")
        print(f"  Padding: {pads}")
        if group:
            print(f"  Group: {group}")
        
        # Get output shape if available
        output_shape = get_tensor_shape(i.output[0])
        if output_shape and len(output_shape) >= 4:
            print(f"  Output: Batch: {output_shape[0]}, Channels: {output_shape[1]}, Height: {output_shape[2]}, Width: {output_shape[3]}")
        
        print("-" * 60)
    
    # Print basic info for other important layer types
    elif i.op_type in ['MaxPool', 'AveragePool', 'GlobalAveragePool']:
        print(f"{i.op_type} Layer: {i.name}")
        
        # Get kernel, strides, pads for pooling layers
        kernel_shape = None
        strides = None
        pads = None
        
        for attr in i.attribute:
            if attr.name == 'kernel_shape':
                kernel_shape = list(attr.ints)
            elif attr.name == 'strides':
                strides = list(attr.ints)
            elif attr.name == 'pads':
                pads = list(attr.ints)
        
        input_shape = get_tensor_shape(i.input[0])
        if input_shape and len(input_shape) >= 4:
            print(f"  Input: Batch: {input_shape[0]}, Channels: {input_shape[1]}, Height: {input_shape[2]}, Width: {input_shape[3]}")
        
        if kernel_shape:
            print(f"  Kernel Size: {kernel_shape}")
        if strides:
            print(f"  Strides: {strides}")
        if pads:
            print(f"  Padding: {pads}")
        
        print("-" * 60)