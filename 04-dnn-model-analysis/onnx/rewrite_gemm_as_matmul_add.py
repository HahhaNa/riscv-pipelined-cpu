import onnx
import numpy as np
from onnx import helper, shape_inference, checker
from onnx import TensorProto
import copy

def create_simplified_linear_subnet(model, node, unique_id):
    """Create a simple MatMul+Add replacement for a Gemm node (much simpler than tiling)"""
    input_name = node.input[0]
    weight_name = node.input[1]
    bias_name = node.input[2] if len(node.input) > 2 else None
    output_name = node.output[0]
    
    prefix = f"simple_linear_{unique_id}"
    def make_name(base):
        return f"{prefix}_{base}"
    
    nodes = []
    
    # Create MatMul node
    matmul_output = make_name("matmul_output") if bias_name else output_name
    matmul_node = helper.make_node(
        'MatMul',
        [input_name, weight_name],
        [matmul_output],
        name=make_name("matmul")
    )
    nodes.append(matmul_node)
    
    # Add bias if needed
    if bias_name:
        bias_node = helper.make_node(
            'Add',
            [matmul_output, bias_name],
            [output_name],
            name=make_name("add_bias")
        )
        nodes.append(bias_node)
    
    return nodes

def replace_linear_with_simple_ops(model_path, output_path):
    """Replace Gemm operations with simpler MatMul+Add operations"""
    model = onnx.load(model_path)
    
    # Create modified model
    new_model = copy.deepcopy(model)
    
    # Find Linear/Gemm nodes
    linear_nodes = []
    for i, node in enumerate(model.graph.node):
        if node.op_type == 'Gemm':
            linear_nodes.append((i, node))
    
    print(f"Found {len(linear_nodes)} Linear/Gemm nodes to replace")
    
    # Create new nodes list without the Linear nodes
    new_nodes = []
    replaced_indices = set()
    
    # Process all nodes
    for i, node in enumerate(model.graph.node):
        if i in replaced_indices:
            continue
            
        if node.op_type == 'Gemm':
            print(f"Replacing Gemm node {i}: {node.name}")
            subgraph_nodes = create_simplified_linear_subnet(model, node, i)
            new_nodes.extend(subgraph_nodes)
            replaced_indices.add(i)
        else:
            new_nodes.append(node)
    
    # Create new graph with original inputs/outputs/initializers
    new_graph = helper.make_graph(
        new_nodes,
        model.graph.name,
        model.graph.input,
        model.graph.output,
        initializer=model.graph.initializer,
        value_info=model.graph.value_info
    )
    
    # Create new model preserving metadata
    replaced_model = helper.make_model(
        new_graph,
        producer_name=model.producer_name if hasattr(model, 'producer_name') else "onnx-simplifier",
        producer_version=model.producer_version if hasattr(model, 'producer_version') else "1.0",
        domain=model.domain if hasattr(model, 'domain') else "",
        model_version=model.model_version if hasattr(model, 'model_version') else 1,
        doc_string=model.doc_string if hasattr(model, 'doc_string') else "",
        opset_imports=model.opset_import  # Preserve original opsets
    )
    
    # Run shape inference 
    try:
        replaced_model = shape_inference.infer_shapes(replaced_model)
        print("Shape inference successful")
    except Exception as e:
        print(f"Warning: Shape inference failed: {e}")
    
    # Validate the model
    try:
        checker.check_model(replaced_model)
        print("Model validation passed")
    except Exception as e:
        print(f"Warning: Model validation failed: {e}")
    
    # Save the model
    onnx.save(replaced_model, output_path)
    print(f"Simplified model saved to {output_path}")
    
    return replaced_model

def verify_model_equivalence(original_path, transformed_path, num_samples=100):
    """Verify that the transformed model produces the same outputs as the original"""
    try:
        import onnxruntime as ort
        
        original_session = ort.InferenceSession(original_path)
        transformed_session = ort.InferenceSession(transformed_path)
        
        # Get input details
        input_name = original_session.get_inputs()[0].name
        input_shape = original_session.get_inputs()[0].shape
        
        # Handle dynamic dimensions
        concrete_shape = []
        for dim in input_shape:
            if isinstance(dim, str) or dim is None:
                concrete_shape.append(1)
            else:
                concrete_shape.append(dim)
        
        # Get output names
        original_output_name = original_session.get_outputs()[0].name
        transformed_output_name = transformed_session.get_outputs()[0].name
        
        success_count = 0
        
        # Test with random inputs
        for i in range(num_samples):
            input_data = np.random.randn(*concrete_shape).astype(np.float32)
            
            original_output = original_session.run([original_output_name], {input_name: input_data})[0]
            transformed_output = transformed_session.run([transformed_output_name], {input_name: input_data})[0]
            
            if np.allclose(original_output, transformed_output, atol=1e-5):
                success_count += 1
            else:
                max_diff = np.max(np.abs(original_output - transformed_output))
                print(f"Sample {i+1}: Outputs differ by max {max_diff}")
        
        print(f"Verification: {success_count}/{num_samples} samples match")
        return success_count == num_samples
    
    except Exception as e:
        print(f"Error during verification: {e}")
        import traceback
        traceback.print_exc()
        return False

# Usage example
if __name__ == "__main__":
    input_model = "alexnet.onnx"
    output_model = "alexnet_simplified.onnx"
    
    # Replace Gemm with simple MatMul+Add
    replace_linear_with_simple_ops(input_model, output_model)
    
    # Verify the models are equivalent
    is_equivalent = verify_model_equivalence(input_model, output_model)
    
    if is_equivalent:
        print("The simplified model is mathematically equivalent to the original")
    else:
        print("Warning: The simplified model may not be equivalent to the original")