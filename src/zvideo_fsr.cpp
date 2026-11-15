#include "zvideo_fsr.h"

#include <stdio.h>

#include "shaders/fsr_easu.frag.dxil.h"
#include "shaders/fsr_rcas.frag.dxil.h"

static const float fsr_sharpness_stops = 0.7f;

static SDL_GPUDevice *fsr_device = NULL;
static SDL_GPUShader *easu_shader = NULL;
static SDL_GPUShader *rcas_shader = NULL;
static SDL_GPURenderState *easu_state = NULL;
static SDL_GPURenderState *rcas_state = NULL;
static SDL_Texture *easu_tex = NULL;
static int easu_w = 0;
static int easu_h = 0;

static SDL_GPUShader *create_shader(const unsigned char *code, unsigned int code_len)
{
	SDL_GPUShaderCreateInfo info;
	SDL_zero(info);
	info.code = code;
	info.code_size = code_len;
	info.entrypoint = "main";
	info.format = SDL_GPU_SHADERFORMAT_DXIL;
	info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
	info.num_samplers = 1;
	info.num_uniform_buffers = 1;

	SDL_GPUShader *shader = SDL_CreateGPUShader(fsr_device, &info);
	if(!shader) fprintf(stderr, "FSR shader: %s\n", SDL_GetError());
	return shader;
}

static SDL_GPURenderState *create_state(SDL_Renderer *renderer, SDL_GPUShader *shader)
{
	SDL_GPURenderStateCreateInfo info;
	SDL_zero(info);
	info.fragment_shader = shader;

	SDL_GPURenderState *state = SDL_CreateGPURenderState(renderer, &info);
	if(!state) fprintf(stderr, "FSR render state: %s\n", SDL_GetError());
	return state;
}

bool ZVideoFSR_Init(SDL_Renderer *renderer)
{
	ZVideoFSR_Shutdown();

	fsr_device = SDL_GetGPURendererDevice(renderer);
	if(!fsr_device || !(SDL_GetGPUShaderFormats(fsr_device) & SDL_GPU_SHADERFORMAT_DXIL))
	{
		fprintf(stderr, "FSR: no Direct3D 12 GPU renderer with DXIL shaders\n");
		fsr_device = NULL;
		return false;
	}

	easu_shader = create_shader(fsr_easu_frag_dxil, fsr_easu_frag_dxil_len);
	rcas_shader = create_shader(fsr_rcas_frag_dxil, fsr_rcas_frag_dxil_len);
	if(easu_shader) easu_state = create_state(renderer, easu_shader);
	if(rcas_shader) rcas_state = create_state(renderer, rcas_shader);

	if(!easu_state || !rcas_state)
	{
		ZVideoFSR_Shutdown();
		return false;
	}

	return true;
}

void ZVideoFSR_Shutdown()
{
	if(easu_tex) { SDL_DestroyTexture(easu_tex); easu_tex = NULL; }
	if(easu_state) { SDL_DestroyGPURenderState(easu_state); easu_state = NULL; }
	if(rcas_state) { SDL_DestroyGPURenderState(rcas_state); rcas_state = NULL; }
	if(easu_shader) { SDL_ReleaseGPUShader(fsr_device, easu_shader); easu_shader = NULL; }
	if(rcas_shader) { SDL_ReleaseGPUShader(fsr_device, rcas_shader); rcas_shader = NULL; }
	fsr_device = NULL;
	easu_w = 0;
	easu_h = 0;
}

bool ZVideoFSR_Render(SDL_Renderer *renderer, SDL_Texture *frame, int frame_w, int frame_h)
{
	if(!easu_state || !rcas_state) return false;

	SDL_FRect rect;
	if(!SDL_GetRenderLogicalPresentationRect(renderer, &rect)) return false;

	int out_w = (int)(rect.w + 0.5f);
	int out_h = (int)(rect.h + 0.5f);
	if(out_w < 1 || out_h < 1) return false;

	if(!easu_tex || out_w != easu_w || out_h != easu_h)
	{
		if(easu_tex) SDL_DestroyTexture(easu_tex);
		easu_tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, out_w, out_h);
		if(!easu_tex) return false;
		SDL_SetTextureScaleMode(easu_tex, SDL_SCALEMODE_NEAREST);
		easu_w = out_w;
		easu_h = out_h;
	}

	float easu_uniforms[4] = { (float)frame_w, (float)frame_h, (float)out_w, (float)out_h };
	float rcas_uniforms[4] = { (float)out_w, (float)out_h, fsr_sharpness_stops, 0.0f };
	SDL_SetGPURenderStateFragmentUniforms(easu_state, 0, easu_uniforms, sizeof(easu_uniforms));
	SDL_SetGPURenderStateFragmentUniforms(rcas_state, 0, rcas_uniforms, sizeof(rcas_uniforms));

	SDL_SetRenderTarget(renderer, easu_tex);
	SDL_SetGPURenderState(renderer, easu_state);
	SDL_RenderTexture(renderer, frame, NULL, NULL);
	SDL_SetGPURenderState(renderer, NULL);
	SDL_SetRenderTarget(renderer, NULL);

	SDL_RenderClear(renderer);
	SDL_SetGPURenderState(renderer, rcas_state);
	SDL_RenderTexture(renderer, easu_tex, NULL, NULL);
	SDL_SetGPURenderState(renderer, NULL);

	return true;
}
