// Offline retrieval augmented generation, without a graphics component.
#include "litert_common.h"
#include "util.h"
#include <c/embedding_engine.h>
#include <c/conversation.h>
#include "external/json.hpp"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <sys/stat.h>
#include <unistd.h>

static std::string find_embedding_model()
{
	std::vector<std::string> roots;
	const char* cli_dir = getenv("LITERT_LM_DIR");
	const char* home = getenv("HOME");
	if (cli_dir && *cli_dir) roots.push_back(std::string(cli_dir) + "/models");
	else if (home && *home) roots.push_back(std::string(home) + "/.litert-lm/models");
	roots.push_back("/opt/litert-lm/models");
	const char* candidates[] = {
		"embeddinggemma-2-740m/model.litertlm",
		"embeddinggemma-2-740m.litertlm/model.litertlm",
		"embeddinggemma-2-740m.litertlm"
	};
	for (const auto& root : roots)
	{
		for (const char* candidate : candidates)
		{
			const std::string path = root + "/" + candidate;
			struct stat st;
			if (stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode) && access(path.c_str(), R_OK) == 0) return path;
		}
	}
	return "";
}

static void check(LiteRtLmStatusCode status)
{
	if (status != kLiteRtLmStatusOk)
	{
		fprintf(stderr, "LiteRT-LM RAG call failed: %d\n", int(status));
		abort();
	}
}

static std::vector<float> embed(LiteRtLmEmbeddingEngine* engine,
	LiteRtLmEmbeddingOptions* options, const std::string& text)
{
	LiteRtLmInputData* input = nullptr;
	check(litert_lm_input_data_create(kLiteRtLmInputDataTypeText, text.data(), text.size(), &input));
	const LiteRtLmInputData* inputs[] = {input};
	LiteRtLmEmbeddingResponse* response = nullptr;
	check(litert_lm_embedding_engine_compute_embedding(engine, inputs, 1, options, &response));
	size_t size = 0;
	const float* values = nullptr;
	check(litert_lm_embedding_response_get_size(response, &size));
	check(litert_lm_embedding_response_get_values(response, &values));
	assert(size > 0 && values);
	std::vector<float> result(values, values + size);
	litert_lm_embedding_response_delete(response);
	litert_lm_input_data_delete(input);
	return result;
}

static double cosine(const std::vector<float>& a, const std::vector<float>& b)
{
	assert(a.size() == b.size());
	double dot = 0, aa = 0, bb = 0;
	for (size_t i = 0; i < a.size(); i++)
	{
		assert(std::isfinite(a[i]) && std::isfinite(b[i]));
		dot += double(a[i]) * b[i];
		aa += double(a[i]) * a[i];
		bb += double(b[i]) * b[i];
	}
	assert(aa > 0 && bb > 0);
	return dot / sqrt(aa * bb);
}

int main(int argc, char** argv)
{
	litert_config_t cfg;
	cfg.backend = "cpu";
	cfg.max_output_tokens = 48;
	std::string embedding_model;
	const char* env = getenv("LITERT_EMBEDDING_MODEL_PATH");
	if (env) embedding_model = env;
	for (int i = 1; i < argc; i++)
	{
		if (match(argv[i], "-h", "--help"))
		{
			printf("Offline operations handbook RAG (EmbeddingGemma 2).\n"
				"--embedding-model <file>  EmbeddingGemma 2 .litertlm file\n"
				"                         or LITERT_EMBEDDING_MODEL_PATH; otherwise\n"
				"                         search standard LiteRT-LM model stores\n");
			litert_show_usage();
			return 0;
		}
		if (strcmp(argv[i], "--embedding-model") == 0)
		{
			embedding_model = get_string_arg(argv, ++i, argc);
			continue;
		}
		if (litert_parse_cmdopt(i, argc, argv, cfg)) continue;
		fprintf(stderr, "Unknown parameter: %s\n", argv[i]);
		return 1;
	}
	cfg.model_path = litert_find_model(cfg.model_path);
	if (embedding_model.empty()) embedding_model = find_embedding_model();
	if (embedding_model.empty() || cfg.model_path.empty())
	{
		printf("RAG requires a text model (--model/LITERT_MODEL_PATH) and an\n"
			"EmbeddingGemma 2 model in a standard store or supplied with\n"
			"--embedding-model/LITERT_EMBEDDING_MODEL_PATH. Skipping.\n");
		return 77;
	}

	LiteRtLmEmbeddingEngineSettings* settings = nullptr;
	LiteRtLmEmbeddingEngine* engine = nullptr;
	printf("Using embedding model: %s\n", embedding_model.c_str());
	check(litert_lm_embedding_engine_settings_create(embedding_model.c_str(), cfg.backend.c_str(), nullptr, nullptr, &settings));
	check(litert_lm_embedding_engine_settings_set_num_threads(settings, 2));
	if (litert_lm_embedding_engine_create(settings, &engine) != kLiteRtLmStatusOk)
	{
		litert_lm_embedding_engine_settings_delete(settings);
		fprintf(stderr, "Embedding backend unavailable. Skipping.\n");
		return 77;
	}
	LiteRtLmEmbeddingOptions* options = nullptr;
	check(litert_lm_embedding_options_create(&options));
	check(litert_lm_embedding_options_set_normalize(options, true));
	check(litert_lm_embedding_options_set_output_size(options, 256));
	check(litert_lm_embedding_options_set_input_overflow_strategy(options, kLiteRtLmInputOverflowStrategyError));

	// Keep this order in sync with the lavatube RAG replay checker.
	const std::string documents[] = {
		"The staff cafeteria serves lunch from noon until two. Vegetarian meals are available.",
		"The Aurora relay cabinet access code is 731942. Use this code to unlock the cabinet for maintenance.",
		"The backup battery must be charged monthly. Replace damaged power cables before charging."
	};
	const std::string question = "What is the access code to unlock the Aurora relay cabinet?";
	std::vector<std::vector<float>> corpus;
	for (const auto& document : documents)
	{
		corpus.push_back(embed(engine, options, "task: search result | text: " + document));
	}
	const auto query = embed(engine, options, "task: search query | text: " + question);
	size_t best = 0;
	double score = -2;
	for (size_t i = 0; i < corpus.size(); i++)
	{
		double candidate = cosine(query, corpus[i]);
		printf("Document %zu similarity: %.6f\n", i, candidate);
		if (candidate > score)
		{
			best = i;
			score = candidate;
		}
	}
	const char* null_run = getenv("TOOLSTEST_NULL_RUN");
	const bool validate = !null_run || strcmp(null_run, "1") != 0;
	if (validate) assert(best == 1);
	printf("Retrieved document %zu: %s\n", best, documents[best].c_str());

	// Keep embedding settings alive until generation finishes, so the capture
	// contains both stages even when engines are destroyed between them.
	litert_lm_embedding_options_delete(options);
	litert_lm_embedding_engine_delete(engine);
	litert_context_t ctx;
	if (!litert_init(ctx, cfg))
	{
		litert_lm_embedding_engine_settings_delete(settings);
		return 77;
	}
	LiteRtLmConversationConfig* conversation_config = nullptr;
	LiteRtLmConversation* conversation = nullptr;
	check(litert_lm_conversation_config_create(&conversation_config));
	check(litert_lm_conversation_config_set_session_config(conversation_config, ctx.session_config));
	check(litert_lm_conversation_create(ctx.engine, conversation_config, &conversation));
	const std::string prompt = "Answer the question using only the context. "
		"Return only the access code, with no explanation.\nContext: " + documents[best] +
		"\nQuestion: " + question;
	const nlohmann::json message = {{"role", "user"}, {"content", {{{"type", "text"}, {"text", prompt}}}}};
	LiteRtLmJsonResponse* response = nullptr;
	check(litert_lm_conversation_send_message(conversation, message.dump().c_str(), nullptr, nullptr, &response));
	const char* json = nullptr;
	check(litert_lm_json_response_get_string(response, &json));
	const auto decoded = nlohmann::json::parse(json ? json : "", nullptr, false);
	assert(decoded.is_object() && decoded.contains("content"));
	std::string answer;
	for (const auto& part : decoded["content"])
	{
		if (part.value("type", "") == "text") answer += part.value("text", "");
	}
	printf("Answer: %s\n", answer.c_str());
	if (validate) assert(answer.find("731942") != std::string::npos);
	litert_lm_json_response_delete(response);
	litert_lm_conversation_delete(conversation);
	litert_lm_conversation_config_delete(conversation_config);
	litert_cleanup(ctx);
	litert_lm_embedding_engine_settings_delete(settings);
	return 0;
}
