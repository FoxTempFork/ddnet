#ifndef GAME_EDITOR_MAPITEMS_IMAGE_H
#define GAME_EDITOR_MAPITEMS_IMAGE_H

#include <base/types.h>

#include <engine/graphics.h>

#include <game/editor/auto_map.h>
#include <game/editor/map_object.h>

#include <memory>

class CEditorImage : public CImageInfo, public CMapObject
{
	// Embedded pixels are immutable until the entire image is replaced.
	// Only the bytes, never the editor or its texture, may outlive a tab.
	std::shared_ptr<uint8_t[]> m_pEmbeddedPixels;

public:
	void CopyEmbeddedPixels(const void *pData);
	std::shared_ptr<const void> EmbeddedPixels() const { return m_pEmbeddedPixels; }

	explicit CEditorImage(CEditorMap *pMap);
	~CEditorImage() override;
	void OnAttach(CEditorMap *pMap) override;

	void AnalyseTileFlags();
	void Free();

	CEditorImage &operator=(CImageInfo &&Other);

	IGraphics::CTextureHandle m_Texture;
	int m_External = 0;
	char m_aName[IO_MAX_PATH_LENGTH] = "";
	unsigned char m_aTileFlags[256];

	CAutomapper m_Automapper;
};

#endif
