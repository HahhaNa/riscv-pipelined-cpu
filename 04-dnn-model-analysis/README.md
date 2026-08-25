# DNN model analysis

Where the memory and the arithmetic actually go in a trained network. The exercise was to
answer that twice over — once from the ONNX graph in Python, once from a TorchScript module
in C++ — and to check the two agree.

The subject is AlexNet, analysed in two variants: the stock torchvision model, and a
"modified" one in which each convolution has been split into four parallel convolutions whose
output channels concatenate back to the original count. Every analyzer takes both and prints
them side by side, so what the split costs — and what it doesn't — is visible.

## Layout

```
onnx/                    graph-level work in Python
profiling/               runtime profiling with torch.profiler
torchscript-analyzer/    the same questions asked of a traced .pt module, in C++
```

## ONNX

| Script | What it does |
|---|---|
| `export_alexnet.py` | Exports torchvision AlexNet to `alexnet.onnx`. Starting point for everything else. |
| `inspect_conv_attributes.py` | Walks the graph and prints kernel size, stride and padding for every Conv and Pool node, with the inferred input shape. |
| `rewrite_gemm_as_matmul_add.py` | Graph surgery: replaces each `Gemm` node with an equivalent `MatMul` + `Add` pair, then re-runs both models under onnxruntime on random input and asserts the outputs match to 1e-5. |
| `export_efficientnet_subgraph.py` | Exports EfficientNet-B1, runs shape inference, then uses `onnx.utils.extract_model` to cut a subgraph out by input/output tensor name. |
| `onnx_to_torchscript.py` | Round-trips an ONNX file back to PyTorch via `onnx2torch` and traces it to TorchScript — the bridge that feeds the C++ analyzers. |

Shape inference matters more than it looks: without `infer_shapes` the graph only carries
shapes for inputs, outputs and initializers, so intermediate tensors read as unknown and
none of the memory arithmetic is possible.

## Profiling

`profiling/profile_resnet18.py` trains ResNet-18 on CIFAR-10 for a handful of steps under
`torch.profiler`, with `record_shapes`, `profile_memory` and `with_stack` on, and writes a
TensorBoard trace to `./log/resnet18`.

```bash
python profile_resnet18.py
tensorboard --logdir=./log --port=10000
```

## TorchScript analyzer (C++)

Four small libtorch programs, each loading a traced `.pt` module and reporting one thing.
The interesting part is that a traced module gives you the parameter tree directly but *not*
the intermediate activation shapes, so those have to be propagated by hand from the conv and
pooling parameters — which is why `operator_shapes.cc` and `activation_memory.cc` are the
long ones.

| Program | Reports |
|---|---|
| `parameter_memory.cc` | Per-tensor and total parameter count, and the bytes needed to store the weights. |
| `operator_shapes.cc` | Operator execution list with input and output tensor shape for each. |
| `activation_memory.cc` | Bytes of activation storage per layer, and the peak across the network. |
| `flops.cc` | FLOPs per layer, broken down by operation type, and the network total. |

Build:

```bash
# libtorch must be unpacked somewhere first — the course container has it at ~/libtorch
cmake -B build -DCMAKE_PREFIX_PATH=/path/to/libtorch
cmake --build build
```

Each binary takes two models, original then modified:

```bash
python trace_resnet18.py                        # produces a traced .pt to try the tooling on
./build/parameter_memory alexnet.pt alexnet_modified.pt
```

## Notes

`inspect_conv_attributes.py` started life as a notebook cell; the loader and shape-inference
call at the top were added so it runs as a script. The rest is unchanged.

The ONNX and TorchScript model files are not committed — AlexNet alone is 240 MB. Run
`export_alexnet.py` and `onnx_to_torchscript.py` to regenerate them.

`onnx/` also drew on graph-walking helpers supplied with the course (tensor size, bandwidth
and attribute dumps for ONNX); those are the course's code and are not reproduced here.
