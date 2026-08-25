import torch
import onnx
from onnx2torch import convert

# 載入 ONNX 模型
onnx_model_path = "efficientnet-b1-subgraph.onnx"
onnx_model = onnx.load(onnx_model_path)

# 轉換為 PyTorch 模型
pytorch_model = convert(onnx_model)

# 創建範例輸入（根據你的模型調整形狀）
example_input = torch.randn(1, 3, 224, 224)

# 轉換為 TorchScript (JIT)
scripted_model = torch.jit.trace(pytorch_model, example_input)

# 儲存 JIT 模型
scripted_model.save("efficientnet-b1-subgraph.pt")