/*
 * (C) 2027 see Authors.txt
 *
 * This file is part of MPC-HC.
 *
 * MPC-HC is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * MPC-HC is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "stdafx.h"
#include "SlotOnWarp.h"

#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>

using Microsoft::WRL::ComPtr;

#define CHECK_HR(call) Check(call, #call)

namespace
{
    void Check(HRESULT hr, const char* what)
    {
        if (FAILED(hr)) {
            char text[16];
            sprintf_s(text, "0x%08lx", hr);
            throw std::runtime_error(std::string(what) + " failed: " + text);
        }
    }

    // A quad over the whole area, with the texture from corner to corner, like the
    // renderer's vertices together with vs_simple.hlsl.
    const char quad[] = R"hlsl(
void main(uint i : SV_VertexID, out float4 pos : SV_Position, out float2 coord : TEXCOORD)
{
    coord = float2(i >> 1, 1 - (i & 1));
    pos = float4(coord.x * 2 - 1, 1 - coord.y * 2, 0, 1);
}
)hlsl";

    ComPtr<ID3DBlob> Compile(const char* text, const char* target, std::string& messages)
    {
        // the arguments of CompileShader() in the renderer's Shaders.cpp
        ComPtr<ID3DBlob> code, errors;
        const HRESULT hr = D3DCompile(text, strlen(text), nullptr, nullptr, nullptr, "main", target, 0, 0, &code, &errors);
        messages = errors ? static_cast<const char*>(errors->GetBufferPointer()) : "";
        if (FAILED(hr)) {
            throw std::runtime_error(messages);
        }
        return code;
    }
}

struct SlotOnWarp::Device {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<ID3D11VertexShader> vertexShader;
    ComPtr<ID3D11SamplerState> point;
    ComPtr<ID3D11SamplerState> linear;
    ComPtr<ID3DBlob> code;
    ComPtr<ID3D11PixelShader> pixelShader;

    ComPtr<ID3D11SamplerState> Sampler(D3D11_FILTER filter)
    {
        D3D11_SAMPLER_DESC desc = {};
        desc.Filter = filter;
        desc.AddressU = desc.AddressV = desc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        desc.ComparisonFunc = D3D11_COMPARISON_NEVER;
        desc.MaxLOD = D3D11_FLOAT32_MAX;
        ComPtr<ID3D11SamplerState> sampler;
        CHECK_HR(device->CreateSamplerState(&desc, &sampler));
        return sampler;
    }

    ComPtr<ID3D11Buffer> Constants(const void* data, size_t size)
    {
        D3D11_BUFFER_DESC desc = { UINT(size), D3D11_USAGE_IMMUTABLE, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0 };
        D3D11_SUBRESOURCE_DATA init = { data, 0, 0 };
        ComPtr<ID3D11Buffer> buffer;
        CHECK_HR(device->CreateBuffer(&desc, &init, &buffer));
        return buffer;
    }

    ComPtr<ID3D11Texture2D> Texture(int width, int height, D3D11_USAGE usage, UINT bind, UINT cpu, const Pixel* pixels, int pitch)
    {
        D3D11_TEXTURE2D_DESC desc = { UINT(width), UINT(height), 1, 1, DXGI_FORMAT_R32G32B32A32_FLOAT, { 1, 0 }, usage, bind, cpu, 0 };
        D3D11_SUBRESOURCE_DATA init = { pixels, UINT(pitch * sizeof(Pixel)), 0 };
        ComPtr<ID3D11Texture2D> texture;
        CHECK_HR(device->CreateTexture2D(&desc, pixels ? &init : nullptr, &texture));
        return texture;
    }
};

SlotOnWarp::SlotOnWarp()
    : m(std::make_unique<Device>())
{
    // ps_4_0 is all the renderer asks for, so nothing above its lowest level is used here
    const D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_10_0;
    CHECK_HR(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, &level, 1, D3D11_SDK_VERSION, &m->device, nullptr, &m->context));

    std::string messages;
    const auto code = Compile(quad, "vs_4_0", messages);
    CHECK_HR(m->device->CreateVertexShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &m->vertexShader));

    // m_pSamplerPoint and m_pSamplerLinear of the renderer
    m->point = m->Sampler(D3D11_FILTER_MIN_MAG_MIP_POINT);
    m->linear = m->Sampler(D3D11_FILTER_MIN_POINT_MAG_LINEAR_MIP_POINT);
}

SlotOnWarp::~SlotOnWarp() = default;

std::string SlotOnWarp::SetShader(const char* text)
{
    std::string messages;
    m->code = Compile(text, "ps_4_0", messages);
    m->pixelShader.Reset();
    CHECK_HR(m->device->CreatePixelShader(m->code->GetBufferPointer(), m->code->GetBufferSize(), nullptr, &m->pixelShader));
    return messages;
}

size_t SlotOnWarp::Offset(const char* block, const char* variable) const
{
    ComPtr<ID3D11ShaderReflection> reflection;
    CHECK_HR(D3DReflect(m->code->GetBufferPointer(), m->code->GetBufferSize(), IID_PPV_ARGS(&reflection)));
    D3D11_SHADER_VARIABLE_DESC desc;
    CHECK_HR(reflection->GetConstantBufferByName(block)->GetVariableByName(variable)->GetDesc(&desc));
    return desc.StartOffset;
}

Picture SlotOnWarp::Draw(const Picture& frame, const float* part, const void* values, size_t valuesSize, int width, int height)
{
    // the slot hands the chosen part over as a texture of its own, cut at even pixels
    const auto edge = [](float fraction, int size) { return 2 * int(std::lround(fraction * size / 2)); };
    const int left = edge(part[0], frame.width), top = edge(part[1], frame.height);
    const int texWidth = edge(part[2], frame.width) - left, texHeight = edge(part[3], frame.height) - top;
    const auto source = m->Texture(texWidth, texHeight, D3D11_USAGE_IMMUTABLE, D3D11_BIND_SHADER_RESOURCE, 0, &frame.At(left, top), frame.width);
    // the area doesn't start at 0, 0, so a shader that takes SV_Position for a place in it is caught
    const int x = 3, y = 5;
    const auto target = m->Texture(x + width, y + height, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET, 0, nullptr, 0);
    const auto staging = m->Texture(x + width, y + height, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ, nullptr, 0);

    ComPtr<ID3D11ShaderResourceView> sourceView;
    ComPtr<ID3D11RenderTargetView> targetView;
    CHECK_HR(m->device->CreateShaderResourceView(source.Get(), nullptr, &sourceView));
    CHECK_HR(m->device->CreateRenderTargetView(target.Get(), nullptr, &targetView));

    const float slot[] = { float(texWidth), float(texHeight), 1.0f / texWidth, 1.0f / texHeight,
                           float(x), float(y), float(width), float(height) };
    unsigned char block[256] = {};
    if (valuesSize > sizeof(block)) {
        throw std::runtime_error("the slot takes up to 256 bytes");
    }
    memcpy(block, values, valuesSize);
    const auto slotBlock = m->Constants(slot, sizeof(slot));
    const auto valueBlock = m->Constants(block, sizeof(block));
    ID3D11Buffer* const blocks[] = { slotBlock.Get(), valueBlock.Get() };
    ID3D11SamplerState* const samplers[] = { m->point.Get(), m->linear.Get() };
    const D3D11_VIEWPORT viewport = { float(x), float(y), float(width), float(height), 0, 1 };

    const auto& c = m->context;
    c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    c->VSSetShader(m->vertexShader.Get(), nullptr, 0);
    c->RSSetViewports(1, &viewport);
    c->PSSetShader(m->pixelShader.Get(), nullptr, 0);
    c->PSSetShaderResources(0, 1, sourceView.GetAddressOf());
    c->PSSetSamplers(0, 2, samplers);
    c->PSSetConstantBuffers(0, 2, blocks);
    c->OMSetRenderTargets(1, targetView.GetAddressOf(), nullptr);
    c->Draw(4, 0);
    c->CopyResource(staging.Get(), target.Get());

    D3D11_MAPPED_SUBRESOURCE mapped;
    CHECK_HR(c->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped));
    Picture picture(width, height);
    for (int row = 0; row < height; row++) {
        const auto pixels = reinterpret_cast<const Pixel*>(static_cast<const BYTE*>(mapped.pData) + size_t(y + row) * mapped.RowPitch);
        std::copy_n(pixels + x, width, &picture.At(0, row));
    }
    c->Unmap(staging.Get(), 0);
    return picture;
}
