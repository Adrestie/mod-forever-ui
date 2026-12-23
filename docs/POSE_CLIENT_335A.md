# Ce qui est posé dans E:\World of Warcraft 335a (client avec CoA), et d'où ça vient

1. Addon : Interface\AddOns\ForeverUI, copié de data/addon/ForeverUI (`tools/deploy.py --addon`, outil local, hors git).
2. Data\patch-ForeverUI.MPQ, archive dédiée : l'art de data/art (fichiers .blp sous Interface\ForeverUI) et, depuis le 22/12, 83 fichiers ajoutés pour l'écran de création. Leur liste est dans _work\creation-rendus\fichiers_ajoutes_patch-ForeverUI.txt.
3. L'écran de création, variante CoA, sans GlueXML.toc : notre GlueLocalizationPost.xml (data/glue-creation), qui inclut ForeverUIGlueCreation.xml, et les 14 fichiers qu'il nomme (`deploy.py`, glue_creation_files). Ils sont posés par commit (e34a154, af1293d puis 0be8968 sur GitHub), avec les 68 .blp de races et de classes.
4. Extension : Extensions\wxl-forever-ui, copiée de extension/ (wxl-forever-ui.dll, wxl.json). Elle demande WarcraftXL.dll, qui ouvre 255 archives de patch. Depuis le 23/12, elle cadre aussi l'écran de création (échelle par race et sexe sur 0x4E0160, vue abaissée par décor sur 0x4C1290 ; table générée par extension/framing/framing_table.py). Réglage sans fermer le jeu : Extensions\wxl-forever-ui\cadrage.txt (facultatif, « taille = 1.0 », « pieds = 0.33 »), relu à chaque changement de race, de sexe, de classe ou d'option. Retour arrière : remettre la DLL du commit d9ba6c9 (`git show d9ba6c9:extension/wxl-forever-ui.dll`), jeu fermé.
5. Ordre : WarcraftXL, extensions et archives CoA d'abord ; patch-ForeverUI.MPQ ensuite. Le GlueXML.toc de patch-CoA-Common doit rester le gagnant.
6. Piège : installer.json livre data/glue entier, GlueXML.toc compris. Dans ce client, cela effacerait les classes CoA de l'écran de création. Ne pas l'utiliser ici tel quel.
7. Serveur : ce fil n’y a rien posé ; je n’ai pas vérifié si les statistiques (DBC et SQL d’installer.json) y sont.
8. L'installation complète, à partir du résultat final, viendra plus tard (décision de Maitre du 22/12, 15:21).
