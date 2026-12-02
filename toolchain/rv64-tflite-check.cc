// Run two real float ADD operators with the board's TensorFlow Lite XNNPACK delegate.
#include <cstdio>
#include <cstring>
#include <memory>

#include <tensorflow/lite/interpreter.h>
#include <tensorflow/lite/kernels/register.h>
#include <tensorflow/lite/model_builder.h>
#include <tensorflow/lite/schema/schema_generated.h>
#include <tensorflow/lite/version.h>

namespace {
constexpr int kElements = 257;

void MakeAddModel(flatbuffers::FlatBufferBuilder& fb) {
    const auto shape = fb.CreateVector<int32_t>({kElements});
    const auto tensor =
        tflite::CreateTensor(fb, shape, tflite::TensorType_FLOAT32);
    const auto tensors = fb.CreateVector({tensor, tensor, tensor});
    const auto options = tflite::CreateAddOptions(fb).Union();
    const auto add = [&](int lhs, int rhs, int out) {
        const auto inputs = fb.CreateVector<int32_t>({lhs, rhs});
        const auto outputs = fb.CreateVector<int32_t>({out});
        return tflite::CreateOperator(fb, 0, inputs, outputs,
                                      tflite::BuiltinOptions_AddOptions, options);
    };
    // Tensor 0 holds x, tensor 1 holds x + x, and tensor 2 holds (x + x) + x.
    const auto operators = fb.CreateVector({add(0, 0, 1), add(1, 0, 2)});
    const auto inputs = fb.CreateVector<int32_t>({0});
    const auto outputs = fb.CreateVector<int32_t>({2});
    const auto graph = tflite::CreateSubGraph(fb, tensors, inputs, outputs, operators);
    const auto graphs = fb.CreateVector({graph});
    const auto add_code =
        tflite::CreateOperatorCode(fb, 0, 0, 1, tflite::BuiltinOperator_ADD);
    const auto codes = fb.CreateVector({add_code});
    const auto buffers = fb.CreateVector({tflite::CreateBuffer(fb)});
    const auto model =
        tflite::CreateModel(fb, TFLITE_SCHEMA_VERSION, codes, graphs, 0, buffers);
    tflite::FinishModelBuffer(fb, model);
}

float InputValue(int index) {
    return index % 2 == 0 ? index + 4.0f : -index - 1.0f;
}
}  // namespace

int main() {
    flatbuffers::FlatBufferBuilder fb;
    MakeAddModel(fb);
    const auto model = tflite::FlatBufferModel::BuildFromBuffer(
        reinterpret_cast<const char*>(fb.GetBufferPointer()), fb.GetSize());
    tflite::ops::builtin::BuiltinOpResolver resolver;
    std::unique_ptr<tflite::Interpreter> interpreter;
    if (!model || tflite::InterpreterBuilder(*model, resolver)(&interpreter) != kTfLiteOk ||
        interpreter->AllocateTensors() != kTfLiteOk) {
        std::fputs("TensorFlow Lite could not initialize the ADD model\n", stderr);
        return 1;
    }
    const auto& plan = interpreter->execution_plan();
    const auto* node =
        plan.size() == 1 ? interpreter->node_and_registration(plan[0]) : nullptr;
    if (!node || !node->first.delegate || !node->second.custom_name ||
        std::strcmp(node->second.custom_name, "TfLiteXNNPackDelegate") != 0) {
        std::fputs("TensorFlow Lite did not dispatch the ADD graph to XNNPACK\n", stderr);
        return 1;
    }
    const auto* params = static_cast<const TfLiteDelegateParams*>(node->first.builtin_data);
    if (!params || !params->nodes_to_replace || params->nodes_to_replace->size != 2) {
        std::fputs("XNNPACK did not take both ADD nodes\n", stderr);
        return 1;
    }
    float* input = interpreter->typed_input_tensor<float>(0);
    if (!input) {
        return 1;
    }
    for (int i = 0; i < kElements; ++i) {
        input[i] = InputValue(i);
    }
    if (interpreter->Invoke() != kTfLiteOk) {
        return 1;
    }
    const float* output = interpreter->typed_output_tensor<float>(0);
    if (!output) {
        return 1;
    }
    for (int i = 0; i < kElements; ++i) {
        if (output[i] != 3.0f * InputValue(i)) {
            std::fprintf(stderr, "Incorrect ADD result at %d: %.9g\n", i, output[i]);
            return 1;
        }
    }
    std::printf("TensorFlow Lite XNNPACK ADD verified %d floats, first results %.0f %.0f\n",
                kElements, output[0], output[1]);
    return 0;
}
