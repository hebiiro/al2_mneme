#include "pch.h"

namespace apn::mneme
{
	//
	// このクラスはプラグインです。
	//
	struct plugin_t
	{
		//
		// プラグインの名前と情報です。
		//
		COMMON_PLUGIN_TABLE common_plugin_table
		{
			L"記憶",
			L"🐍記憶🔖r1",
		};

		//
		// コンフィグハンドルです。
		//
		CONFIG_HANDLE* config = {};

		//
		// 編集ハンドルです。
		//
		EDIT_HANDLE* edit = {};

		//
		// このクラスはリソースです。
		//
		struct resource_t : OBJECT_IMAGE_PARAM
		{
			OBJECT_IMAGE_PARAM param;
			ComPtr<ID3D11Texture2D> texture;

			//
			// コンストラクタです。
			//
			resource_t()
				: param()
				, texture()
			{
				param.sx = param.sy = param.sz = param.alpha = 1.0f;
			}

			//
			// コンストラクタです。
			//
			resource_t(const OBJECT_IMAGE_PARAM& param, const ComPtr<ID3D11Texture2D>& texture)
				: param(param)
				, texture(texture)
			{
			}
		};

		//
		// リソースのマップです。
		//
		std::unordered_map<std::wstring, resource_t> resources;

		//
		// 全てのリソースをリセットします。
		//
		void reset_resources()
		{
			// 全てのリソースを消去します。
			resources.clear();
		}
	} plugin;

	//
	// このクラスはエディタです。
	//
	struct editor_t
	{
		ComPtr<ID3D11Device> d3d_device;
		ComPtr<ID3D11DeviceContext> d3d_device_context;

		//
		// コンストラクタです。
		//
		editor_t()
		{
			// 編集ハンドルが無効の場合は何もしません。
			if (!plugin.edit) return;

			// 編集ハンドルからデバイスを取得します。
			d3d_device = plugin.edit->get_direct3d_device();
			if (!d3d_device) return;

			// デバイスから即時コンテキストを取得します。
			plugin.edit->get_direct3d_device()->GetImmediateContext(&d3d_device_context);
			if (!d3d_device_context) return;
		}

		//
		// エディタが有効の場合は真を返します。
		//
		inline operator bool() const { return !!d3d_device_context; }

		//
		// 指定されたテクスチャを複製して返します。
		//
		ComPtr<ID3D11Texture2D> clone_texture(ID3D11Texture2D* texture)
		{
			// 引数が無効の場合は失敗します。
			if (!d3d_device || !d3d_device_context || !texture) return {};

			// テクスチャの記述子を取得します。
			D3D11_TEXTURE2D_DESC desc {};
			texture->GetDesc(&desc);

			// 確実にコピーできるように、テクスチャの記述子を調整します。
			if (desc.Usage == D3D11_USAGE_IMMUTABLE)
			{
				desc.Usage = D3D11_USAGE_DEFAULT;
				desc.CPUAccessFlags = 0;
			}

			// テクスチャを新規作成します。
			ComPtr<ID3D11Texture2D> out_texture;
			auto hr = d3d_device->CreateTexture2D(&desc, nullptr, &out_texture);
			if (!out_texture) return {};

			// テクスチャの内容をコピーします。
			d3d_device_context->CopyResource(out_texture.Get(), texture);

			// 新規作成したテクスチャを返します。
			return out_texture;
		}
	};

	//
	// このクラスはリソースIDです。
	//
	struct resource_id_t
	{
		int slot;
		LPCWSTR name;

		//
		// リソースIDを文字列化して返します。
		//
		auto to_string() const
		{
			return my::format(L"cache:mneme_{/}_{/}", name, slot);
		}
	};

	//
	// このクラスはフィルタプラグインテーブルです。
	//
	struct filter_plugin_table_t : FILTER_PLUGIN_TABLE
	{
		//
		// フィルタ識別用の文字列です。
		//
		const std::wstring label;
		const std::wstring name;
		const std::wstring information;

		//
		// コンストラクタです。
		//
		filter_plugin_table_t(
			HOST_APP_TABLE* host,
			const std::wstring& label,
			const std::wstring& name,
			const std::wstring& information,
			int flag,
			void** items,
			bool (*func_proc_video)(FILTER_PROC_VIDEO* video),
			bool (*func_proc_audio)(FILTER_PROC_AUDIO* audio) = nullptr,
			void* (*func_create)(int64_t effect_id) = nullptr,
			void (*func_destroy)(int64_t effect_id, void* userdata) = nullptr)
			: label(label)
			, name(name)
			, information(information)
		{
			// フィルタプラグインテーブルを初期化します。
			__super::flag = flag;
			__super::name = this->name.c_str();
			__super::label = this->label.c_str();
			__super::information = this->information.c_str();
			__super::items = items;
			__super::func_proc_video = func_proc_video;
			__super::func_proc_audio = func_proc_audio;
			__super::func_create = func_create;
			__super::func_destroy = func_destroy;

			// フィルタプラグインを登録します。
			host->register_filter_plugin(this);
		}
	};

	//
	// このクラスはフィルタプラグインテーブルです。
	//
	struct filter_plugin_table2_t : filter_plugin_table_t
	{
		//
		// コンストラクタです。
		//
		filter_plugin_table2_t(
			HOST_APP_TABLE* host,
			const std::wstring& name,
			int flag,
			void** items,
			bool (*func_proc_video)(FILTER_PROC_VIDEO* video),
			bool (*func_proc_audio)(FILTER_PROC_AUDIO* audio) = nullptr,
			void* (*func_create)(int64_t effect_id) = nullptr,
			void (*func_destroy)(int64_t effect_id, void* userdata) = nullptr)
			: filter_plugin_table_t(
				host,
				plugin.common_plugin_table.name,
				my::format(L"[{/}] {/}", plugin.common_plugin_table.name, name),
				L"",
				flag,
				items,
				func_proc_video,
				func_proc_audio,
				func_create,
				func_destroy)
		{
		}
	};

	//
	// このクラスはコピーエフェクトです。
	//
	struct copy_effect_t : filter_plugin_table2_t
	{
		//
		// このクラスはエフェクト項目です。
		//
		inline static struct items_t
		{
			//
			// エフェクト項目です。
			//
			inline static auto copy_from_slot = FILTER_ITEM_TRACK { L"コピー元スロット", 0, 0, 100, 1 };
			inline static auto copy_from_name = FILTER_ITEM_STRING { L"コピー元ID", L"" };
			inline static auto copy_to_slot = FILTER_ITEM_TRACK { L"コピー先スロット", 1, 1, 100, 1 };
			inline static auto copy_to_name = FILTER_ITEM_STRING { L"コピー先ID", L"" };
			inline static auto flag_cut = FILTER_ITEM_CHECK(L"切り取り (消去)", false);

			//
			// エフェクト項目の配列です。
			//
			inline static void* array[] =
			{
				&copy_from_slot,
				&copy_from_name,
				&copy_to_slot,
				&copy_to_name,
				&flag_cut,
				nullptr,
			};
		} items;

		//
		// コンストラクタです。
		//
		copy_effect_t(HOST_APP_TABLE* host) : filter_plugin_table2_t(
			host, L"コピー", FLAG_VIDEO | FLAG_FILTER, items.array, func_proc_video)
		{
		}

		//
		// コピーエフェクトの映像処理です。
		//
		inline static bool func_proc_video(FILTER_PROC_VIDEO* video)
		{
			// エディタを作成します。
			editor_t editor;

			// エディタが無効の場合は何もしません。
			if (!editor) return false;

			// コピー元を取得します。
			auto copy_from = resource_id_t {
				(int)items.copy_from_slot.value,
				items.copy_from_name.value,
			};

			// コピー先を取得します。
			auto copy_to = resource_id_t {
				(int)items.copy_to_slot.value,
				items.copy_to_name.value,
			};

			// カットするかどうかのフラグを取得します。
			auto flag_cut = items.flag_cut.value;

			// コピー先リソース名を取得します。
			auto dst_resource = copy_to.to_string();

			// コピー元リソースがオブジェクトではない場合は
			if (copy_from.slot > 0)
			{
				// コピー元リソース名を取得します。
				auto src_resource = copy_from.to_string();

				// 既存のリソースをコピーします。
				plugin.resources[dst_resource] = plugin.resources[src_resource];
			}
			// コピー元リソースがオブジェクトの場合は
			else
			{
				// オブジェクトのテクスチャを取得します。
				auto texture = video->get_image_texture2d();
				if (!texture) return false;

				// オブジェクトのテクスチャを複製します。
				auto new_texture = editor.clone_texture(texture);
				if (!new_texture) return false;

				// 複製したテクスチャとオブジェクトの映像パラメータをマップに追加します。
				plugin.resources[dst_resource] = { *video->param, new_texture };

				// カットする場合は
				if (flag_cut)
				{
					// オブジェクトの映像を消去します。
					auto r0_clear_image_resource =
						video->clear_image_resource(nullptr, {});
				}
			}

			return true;
		}
	};

	//
	// このクラスは貼り付けエフェクト(メディア版)です。
	//
	struct paste_effect_as_media_t : filter_plugin_table2_t
	{
		//
		// このクラスはエフェクト項目です。
		//
		inline static struct items_t
		{
			//
			// エフェクト項目です。
			//
			inline static auto copy_from_slot = FILTER_ITEM_TRACK { L"コピー元スロット", 1, 1, 100, 1 };
			inline static auto copy_from_name = FILTER_ITEM_STRING { L"コピー元ID", L"" };
			inline static auto flag_size_only = FILTER_ITEM_CHECK(L"サイズのみ", false);

			//
			// エフェクト項目の配列です。
			//
			inline static void* array[] =
			{
				&copy_from_slot,
				&copy_from_name,
				&flag_size_only,
				nullptr,
			};
		} items;

		//
		// コンストラクタです。
		//
		paste_effect_as_media_t(HOST_APP_TABLE* host) : filter_plugin_table2_t(
			host, L"貼り付け (メディア)", FLAG_VIDEO | FLAG_INPUT, items.array, func_proc_video)
		{
		}

		//
		// 貼り付けエフェクト(メディア版)の映像処理です。
		//
		inline static bool func_proc_video(FILTER_PROC_VIDEO* video)
		{
			// エディタを作成します。
			editor_t editor;

			// エディタが無効の場合は何もしません。
			if (!editor) return false;

			// コピー元を取得します。
			auto copy_from = resource_id_t {
				(int)items.copy_from_slot.value,
				items.copy_from_name.value,
			};

			// サイズのみかどうかのフラグを取得します。
			auto flag_size_only = items.flag_size_only.value;

			// コピー元リソース名を取得します。
			auto src_resource = copy_from.to_string();

			// コピー元テクスチャを取得します。
			const auto& src_texture = plugin.resources[src_resource].texture;
			if (!src_texture) return false;

			// テクスチャの記述子を取得します。
			D3D11_TEXTURE2D_DESC desc = {};
			src_texture->GetDesc(&desc);

			// テクスチャのサイズが無効の場合は何もしません。
			if (desc.Width <= 0 || desc.Height <= 0) return false;

			// オブジェクトの映像サイズを変更します。
			video->set_image_data(nullptr, desc.Width, desc.Height);

			// テクスチャの内容をコピーする場合は
			if (!flag_size_only)
			{
				// オブジェクトのテクスチャを取得します。
				auto dst_texture = video->get_image_resource_texture2d(nullptr);
				if (!dst_texture) return false;

				// テクスチャの内容をコピーします。
				editor.d3d_device_context->CopyResource(dst_texture, src_texture.Get());
			}

			// コピー元リソースの映像パラメータに変更します。
			*video->param = plugin.resources[src_resource].param;

			return true;
		}
	};

	//
	// このクラスは貼り付けエフェクト(フィルタ版)です。
	//
	struct paste_effect_as_filter_t : filter_plugin_table2_t
	{
		//
		// このクラスはエフェクト項目です。
		//
		inline static struct items_t
		{
			//
			// エフェクト項目です。
			//
			inline static auto copy_from_slot = FILTER_ITEM_TRACK { L"コピー元スロット", 1, 1, 100, 1 };
			inline static auto copy_from_name = FILTER_ITEM_STRING { L"コピー元ID", L"" };
			inline static auto flag_size_only = FILTER_ITEM_CHECK(L"サイズのみ", false);

			//
			// エフェクト項目の配列です。
			//
			inline static void* array[] =
			{
				&copy_from_slot,
				&copy_from_name,
				&flag_size_only,
				nullptr,
			};
		} items;

		//
		// コンストラクタです。
		//
		paste_effect_as_filter_t(HOST_APP_TABLE* host) : filter_plugin_table2_t(
			host, L"貼り付け (フィルタ)", FLAG_VIDEO | FLAG_FILTER, items.array, func_proc_video)
		{
		}

		//
		// 貼り付けエフェクト(フィルタ版)の映像処理です。
		//
		inline static bool func_proc_video(FILTER_PROC_VIDEO* video)
		{
			// エディタを作成します。
			editor_t editor;

			// エディタが無効の場合は何もしません。
			if (!editor) return false;

			// コピー元を取得します。
			auto copy_from = resource_id_t {
				(int)items.copy_from_slot.value,
				items.copy_from_name.value,
			};

			// サイズのみかどうかのフラグを取得します。
			auto flag_size_only = items.flag_size_only.value;

			// コピー元リソース名を取得します。
			auto src_resource = copy_from.to_string();

			// コピー元リソースを取得します。
			const auto& src_texture = plugin.resources[src_resource].texture;
			if (!src_texture) return false;

			// テクスチャの記述子を取得します。
			D3D11_TEXTURE2D_DESC desc = {};
			src_texture->GetDesc(&desc);

			// テクスチャのサイズが無効の場合は何もしません。
			if (desc.Width <= 0 || desc.Height <= 0) return false;

			// リソース名です。
			auto object_resource = nullptr;
			auto temp_resource = L"tempbuffer";

			// オブジェクトの映像を維持したままリサイズします。
			{
				// オブジェクトの映像をテンポラリバッファにコピーします。
				auto r0_copy_image_resource =
					video->copy_image_resource(temp_resource, object_resource);

				// オブジェクトの映像サイズを変更します。
				video->set_image_data(object_resource, desc.Width, desc.Height);

				// オブジェクトの映像を初期化します。
				auto r0_clear_image_resource =
					video->clear_image_resource(object_resource, {});

				// テンポラリバッファからオブジェクトの映像を復元します。
				auto r0_draw_image_to_resource =
					video->draw_image_to_resource(object_resource, temp_resource,
						0.0f, 0.0f, 0.0f,
						0.0f, 0.0f, 0.0f,
						1.0f, 1.0f, 1.0f,
						1.0f);
			}

			// テクスチャの内容をコピーする場合は
			if (!flag_size_only)
			{
				// テンポラリバッファを作成します。
				video->create_image_resource(temp_resource, nullptr, desc.Width, desc.Height);
				auto r0_clear_image_resource = video->clear_image_resource(temp_resource, {});

				// テンポラリバッファのテクスチャを取得します。
				auto dst_texture = video->get_image_resource_texture2d(temp_resource);
				if (!dst_texture) return false;

				// テクスチャの内容をテンポラリバッファにコピーします。
				editor.d3d_device_context->CopyResource(dst_texture, src_texture.Get());

				// テンポラリバッファをオブジェクトに描画します。
				auto r0_draw_image_to_resource =
					video->draw_image_to_resource(object_resource, temp_resource,
						0.0f, 0.0f, 0.0f,
						0.0f, 0.0f, 0.0f,
						1.0f, 1.0f, 1.0f,
						1.0f);
			}

			// コピー元リソースの映像パラメータに変更します。
			*video->param = plugin.resources[src_resource].param;

			return true;
		}
	};

	//
	// コンフィグ初期化関数です。
	//
	EXTERN_C void InitializeConfig(CONFIG_HANDLE* config)
	{
		// コンフィグハンドルを取得します。
		plugin.config = config;
	}

	EXTERN_C COMMON_PLUGIN_TABLE* GetCommonPluginTable()
	{
		// コモンプラグインテーブルを返します。
		return &plugin.common_plugin_table;
	}

	//
	// プラグインを登録します。
	//
	EXTERN_C void RegisterPlugin(HOST_APP_TABLE* host)
	{
		// 編集ハンドルを取得します。
		plugin.edit = host->create_edit_handle();

		// エフェクトを作成して登録します。
		static copy_effect_t copy_effect(host);
		static paste_effect_as_media_t paste_effect_as_media(host);
		static paste_effect_as_filter_t paste_effect_as_filter(host);

		// メニュー項目名です。
		// ホストアプリがポインタとして参照し続けるので、
		// スタティックにする必要があります。
		static const auto clear_cache = my::format(L"{/}\\キャッシュをクリア", plugin.common_plugin_table.name);

		// メニュー項目を登録します。
		host->register_edit_menu(clear_cache.c_str(), [](EDIT_SECTION* edit) { plugin.reset_resources(); });

		// イベントリスナーを登録します。
		// 編集状態の変更をハンドルします。
		host->register_event_listener(EVENT_TYPE::CHANGE_EDIT_STATE, nullptr, [](void* param)
		{
			// 編集ハンドルが無効の場合は何もしません。
			if (!plugin.edit) return;

			// 編集状態を取得します。
			switch (plugin.edit->get_edit_state())
			{
			case plugin.edit->EDIT_STATE_PLAY: // プレビュー再生中
			case plugin.edit->EDIT_STATE_SAVE: // ファイル出力中
				{
					plugin.reset_resources();

					break;
				}
			}
		});
	}

	//
	// エントリポイントです。
	//
	EXTERN_C BOOL APIENTRY DllMain(HMODULE instance, DWORD reason, LPVOID reserved)
	{
		switch (reason)
		{
		case DLL_PROCESS_ATTACH:
			{
				// サブスレッドが起動する度にこのDllMain()が呼ばれるのを防ぎます。
				::DisableThreadLibraryCalls(instance);

				break;
			}
		case DLL_PROCESS_DETACH:
			{
				break;
			}
		}

		return TRUE;
	}
}
