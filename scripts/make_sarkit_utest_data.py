import sys
import sarkit.sicd as sksicd
import sarkit.sicd.projection as sicdproj
from sarkit.sicd.projection import _calc
from sarkit.sicd.projection._sensitivity import SensitivityMatricesMono
import lxml
import numpy as np

def raster(matrix):
    return tuple(*np.reshape(matrix, (1, -1)))

def create_utest_data(sicd_xml):
    sicd_xmltree = lxml.etree.parse(sicd_xml)
    xmlhelp = sksicd.XmlHelper(sicd_xmltree)
    scp = xmlhelp.load("{*}GeoData/{*}SCP/{*}ECF")
    image_plane_normal = np.cross(
        xmlhelp.load("{*}RadarCollection/{*}Area/{*}Plane/{*}XDir/{*}UVectECF"),
        xmlhelp.load("{*}RadarCollection/{*}Area/{*}Plane/{*}YDir/{*}UVectECF"),
    )

    # Project SCP
    projected_scp, delta_gp, success = sksicd.image_to_ground_plane(
        sicd_xmltree,
        [0, 0],
        scp,
        image_plane_normal
    )
    print('scp', scp)
    print('image_plane_normal',image_plane_normal)
    #assert np.allclose(scp, projected_scp, atol=0.1)
    assert success

    proj_metadata = sicdproj.MetadataParams.from_xml(sicd_xmltree)

    generate_imageToScene(sicd_xmltree, scp)
    generate_imageToConstHAE(sicd_xmltree)
    generate_sceneToImage(sicd_xmltree, scp)
    generate_partials(sicd_xmltree, scp, proj_metadata)
    generate_sensitivity(sicd_xmltree, scp, proj_metadata)
    generate_sceneToImageWithAPOs(sicd_xmltree, scp, proj_metadata)
    generate_errorProp(sicd_xmltree)


def generate_imageToScene(sicd_xmltree, scp):
    # Project ND-array around SCP - assumes validity close to SCP
    im_coords = np.random.default_rng(12345).uniform(
        low=-240.0, high=240.0, size=(7, 2)
    )

    print('----- Table for testImageToScene -----')
    rng = np.random.default_rng(456)
    for ii in range(im_coords.shape[0]):
        rnd3 = rng.uniform(low=-1, high=+1, size=3)
        image_plane_normal = rnd3 / np.linalg.norm(rnd3)
        plane_coords, delta_gp, success = sksicd.image_to_ground_plane(
            sicd_xmltree,
            im_coords[ii],
            scp,
            image_plane_normal)
        tag = '' if success else ' // failure'
        print('        %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g,%s'%
                (*image_plane_normal, *im_coords[ii], *plane_coords, tag))


def generate_imageToConstHAE(sicd_xmltree):
    im_coords = np.random.default_rng(12345).uniform(
        low=-240.0, high=240.0, size=(7, 2)
    )

    print('----- Table for testImageToConstHAE -----')
    rng = np.random.default_rng(157)
    for ii in range(im_coords.shape[0]):
        hae = rng.uniform(low=-100, high=+100, size=1)
        plane_coords, delta_gp, success = sksicd.image_to_constant_hae_surface(
            sicd_xmltree,
            im_coords[ii:ii+1,:],
            hae,
            delta_hae_max=0.001)
        tag = '' if success else ' // failure'
        print('        %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g,%s'%
                (*hae, *im_coords[ii], *plane_coords[0], tag))


def generate_sceneToImage(sicd_xmltree, scp):
    # Project ND-array around SCP - assumes validity close to SCP
    scene_coords = np.random.default_rng(789).uniform(
        low=-240.0, high=240.0, size=(7, 3)) + scp
    im_coords, delta_gp, success = sksicd.scene_to_image(sicd_xmltree, scene_coords, delta_gp_s2i=0.0000001)
    assert(success)

    print('----- Table for testSceneToImage -----')
    for ii in range(im_coords.shape[0]):
        print('        %17.14g, %17.14g, %17.14g, %17.14g, %17.14g,'%(*scene_coords[ii], *im_coords[ii]))


def generate_partials(sicd_xmltree, scp, proj_metadata):
    print('----- Data for testPartials -----')
    #mats = sicdproj.compute_sensitivity_matrices(proj_metadata, pt0, u_gpn0)
    smats = sicdproj.compute_sensitivity_matrices(proj_metadata)
    print('const math::linear::MatrixMxN<2,3> s2ip_expected({%.14g, %.14g, %.14g, %.14g, %.14g, %.14g});'%raster(smats.M_IL_PT))

    M_PT_IL = smats.M_PT_GPXY @ smats.M_GPXY_SPXY @ smats.M_SPXY_IL
    print('const math::linear::MatrixMxN<3,2> i2sp_expected({%.14g, %.14g, %.14g, %.14g, %.14g, %.14g});'%raster(M_PT_IL))

    print('const math::linear::MatrixMxN<2,2> sp2ip_expected({%.14g, %.14g, %.14g, %.14g});'%raster(smats.M_SPXY_IL @ smats.M_IL_SPXY))

    print('const math::linear::MatrixMxN<3,1> i2shp_expected({%.14g, %.14g, %.14g});'%raster(smats.MIL_PT_HAE))

    if isinstance(smats, SensitivityMatricesMono):
        M_SPXY_delta_ARP = smats.M_SPXY_IL @ smats.M_IL_RRdot @ smats.M_RRdot_delta_ARP
        M_SPXY_delta_VARP = smats.M_SPXY_IL @ smats.M_IL_RRdot @ smats.M_RRdot_delta_VARP
        #M_SPXY_CLK_SF = smats.M_SPXY_IL @ smats.M_IL_RRdot @ smats.M_RRdot_CLK_SF
        M_SPXY_RRdot = smats.M_SPXY_IL @ smats.M_IL_RRdot @ np.atleast_2d([1, 0]).T

        s2isp = np.hstack((M_SPXY_delta_ARP, M_SPXY_delta_VARP, M_SPXY_RRdot))
        print('const math::linear::MatrixMxN<2,7> s2isp_expected({%.14g, %.14g, %.14g, %.14g, %.14g, %.14g, %.14g, %.14g, %.14g, %.14g, %.14g, %.14g, %.14g, %.14g});'%raster(s2isp))

    else:
        M_IL_delta_Rcv = np.linalg.inv(smats.M_RRdot_IL) @ smats.M_RRdot_delta_Rcv
        M_IL_delta_VRcv = np.linalg.inv(smats.M_RRdot_IL) @ smats.M_RRdot_delta_VRcv
        M_IL_delta_Xmt = np.linalg.inv(smats.M_RRdot_IL) @ smats.M_RRdot_delta_Xmt
        M_IL_delta_VXmt = np.linalg.inv(smats.M_RRdot_IL) @ smats.M_RRdot_delta_VXmt
    """
    u_gpn0 = scp / np.linalg.norm(scp)
    pt0 = scp + [2523, 3251, -9028]

    delta = 0.001
    scene_coords = pt0 + [[0., 0., 0.], [delta, 0., 0.], [0., delta, 0.], [0., 0., delta]]
    im_coords, delta_gp, success = sksicd.scene_to_image(sicd_xmltree, scene_coords, delta_gp_s2i=0.0000001)
    s2ip = ((im_coords[1:] - im_coords[0]) / delta).T

    print('const math::linear::MatrixMxN<2,3> s2ip_expected({%.14g, %.14g, %.14g, %.14g, %.14g, %.14g});'%raster(s2ip))
    """

    pass



def generate_sensitivity(sicd_xmltree, scp, proj_metadata):
    print('----- Data for testSensitivity -----')
    u_gpn0 = scp / np.linalg.norm(scp)
    pt0 = scp + [2523, 3251, -9028]
    smats = sicdproj.compute_sensitivity_matrices(proj_metadata, pt0, u_gpn0)
    #smats = sicdproj.compute_sensitivity_matrices(proj_metadata)

    print('const math::linear::MatrixMxN<2,3> M_SPXY_PT({%.14g, %.14g, %.14g, %.14g, %.14g, %.14g});'%raster(smats.M_SPXY_PT))
    print('const math::linear::MatrixMxN<2,2> M_SPXY_GPXY({%.14g, %.14g, %.14g, %.14g});'%raster(smats.M_SPXY_GPXY))
    print('const math::linear::MatrixMxN<2,2> M_GPXY_SPXY({%.14g, %.14g, %.14g, %.14g});'%raster(smats.M_GPXY_SPXY))
    print('const math::linear::MatrixMxN<3,2> M_PT_GPXY({%.14g, %.14g, %.14g, %.14g, %.14g, %.14g});'%raster(smats.M_PT_GPXY))
    print('const math::linear::MatrixMxN<3,1> MIL_PT_HAE({%.14g, %.14g, %.14g});'%raster(smats.MIL_PT_HAE))
    print('const math::linear::MatrixMxN<2,2> M_RRdot_SPXY({%.14g, %.14g, %.14g, %.14g});'%raster(smats.M_RRdot_SPXY))
    print('const math::linear::MatrixMxN<2,2> M_SPXY_RRdot({%.14g, %.14g, %.14g, %.14g});'%raster(smats.M_SPXY_RRdot))

    print('const math::linear::MatrixMxN<2,3> M_IL_PT({%.14g, %.14g, %.14g, %.14g, %.14g, %.14g});'%raster(smats.M_IL_PT))
    print('const math::linear::MatrixMxN<2,2> M_GPXY_IL({%.14g, %.14g, %.14g, %.14g});'%raster(smats.M_GPXY_IL))
    print('const math::linear::MatrixMxN<2,2> M_SPXY_IL({%.14g, %.14g, %.14g, %.14g});'%raster(smats.M_SPXY_IL))
    print('const math::linear::MatrixMxN<2,2> M_IL_SPXY({%.14g, %.14g, %.14g, %.14g});'%raster(smats.M_IL_SPXY))
    print('const math::linear::MatrixMxN<2,2> M_RRdot_IL({%.14g, %.14g, %.14g, %.14g});'%raster(smats.M_RRdot_IL))
    print('const math::linear::MatrixMxN<2,2> M_IL_RRdot({%.14g, %.14g, %.14g, %.14g});'%raster(smats.M_IL_RRdot))

    if isinstance(smats, SensitivityMatricesMono):
        print('const math::linear::MatrixMxN<2,3> M_RRdot_delta_ARP({%.14g, %.14g, %.14g, %.14g, %.14g, %.14g});'%raster(smats.M_RRdot_delta_ARP))
        print('const math::linear::MatrixMxN<2,3> M_RRdot_delta_VARP({%.14g, %.14g, %.14g, %.14g, %.14g, %.14g});'%raster(smats.M_RRdot_delta_VARP))
        print('const math::linear::MatrixMxN<2,1> M_RRdot_CLK_SF({%.14g, %.14g});'%raster(smats.M_RRdot_CLK_SF))

    else:
        print('const math::linear::MatrixMxN<2,3> M_RRdot_delta_Rcv({%.14g, %.14g, %.14g, %.14g, %.14g, %.14g});'%raster(smats.M_RRdot_delta_Rcv))
        print('const math::linear::MatrixMxN<2,3> M_RRdot_delta_VRcv({%.14g, %.14g, %.14g, %.14g, %.14g, %.14g});'%raster(smats.M_RRdot_delta_VRcv))
        print('const math::linear::MatrixMxN<2,3> M_RRdot_delta_Xmt({%.14g, %.14g, %.14g, %.14g, %.14g, %.14g});'%raster(smats.M_RRdot_delta_Xmt))
        print('const math::linear::MatrixMxN<2,3> M_RRdot_delta_VXmt({%.14g, %.14g, %.14g, %.14g, %.14g, %.14g});'%raster(smats.M_RRdot_delta_VXmt))
        print('const math::linear::MatrixMxN<2,2> M_RRdot_RTF({%.14g, %.14g, %.14g, %.14g});'%raster(smats.M_RRdot_RTF))
        print('const math::linear::MatrixMxN<2,2> M_RRdot_XTF({%.14g, %.14g, %.14g, %.14g});'%raster(smats.M_RRdot_XTF))


def generate_sceneToImageWithAPOs(sicd_xmltree, scp, proj_metadata):
    scene_coords = np.random.default_rng(7890).uniform(low=-240.0, high=240.0, size=(7, 3)) + scp

    if proj_metadata.Collect_Type == 'MONOSTATIC':
        delta_arp = np.random.default_rng(1234).uniform(low=-240.0, high=240.0, size=(7, 3))
        delta_varp = np.random.default_rng(2345).uniform(low=-2.4, high=2.4, size=(7, 3))
        delta_time = np.random.default_rng(3456).uniform(low=-0.00001, high=0.00001, size=(7, 1))

        print('----- Table for testSceneToImageWithAPOs-----')
        for ii in range(scene_coords.shape[0]):
            for jj in range(4):
                if jj == 0: mask = [1, 0, 0]
                if jj == 1: mask = [0, 1, 0]
                if jj == 2: mask = [0, 0, 1]
                if jj == 3: mask = [1, 1, 1]

                apos = sicdproj.AdjustableParameterOffsets(
                    delta_ARP_SCP_COA=mask[0] * delta_arp[ii],
                    delta_VARP=mask[1] * delta_varp[ii],
                    delta_tr_SCP_COA=mask[2] * delta_time[ii],
                    delta_tx_SCP_COA=0.0)
                delta_r = apos.delta_tr_SCP_COA * sarkit._constants.speed_of_light/2
                im_coords, delta_gp, success = _calc.scene_to_image(proj_metadata, scene_coords[ii], delta_gp_s2i=0.0000001, adjust_param_offsets=apos)
                tag = '' if success else ' // failure'
                print('        %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g,%s'%(
                    *scene_coords[ii], *apos.delta_ARP_SCP_COA, *apos.delta_VARP, *delta_r, *im_coords, tag))

        print('----- Table for testImageToSceneWithAPOs -----')
        for ii in range(scene_coords.shape[0]):
            for jj in range(4):
                if jj == 0: mask = [1, 0, 0]
                if jj == 1: mask = [0, 1, 0]
                if jj == 2: mask = [0, 0, 1]
                if jj == 3: mask = [1, 1, 1]

                apos = sicdproj.AdjustableParameterOffsets(
                    delta_ARP_SCP_COA=mask[0] * delta_arp[ii],
                    delta_VARP=mask[1] * delta_varp[ii],
                    delta_tr_SCP_COA=mask[2] * delta_time[ii],
                    delta_tx_SCP_COA=0.0)
                delta_r = apos.delta_tr_SCP_COA * sarkit._constants.speed_of_light/2
                im_coords, delta_gp, success = _calc.scene_to_image(proj_metadata, scene_coords[ii], delta_gp_s2i=0.0000001, adjust_param_offsets=apos)
                tag = '' if success else ' // failure'
                print('        %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g,%s'%(
                    *scene_coords[ii], *apos.delta_ARP_SCP_COA, *apos.delta_VARP, *delta_r, *im_coords, tag))

    elif proj_metadata.Collect_Type == 'BISTATIC':
        delta_tx_arp = np.random.default_rng(1234).uniform(low=-240.0, high=240.0, size=(7, 3))
        delta_tx_varp = np.random.default_rng(2345).uniform(low=-2.4, high=2.4, size=(7, 3))
        delta_rx_arp = np.random.default_rng(3456).uniform(low=-240.0, high=240.0, size=(7, 3))
        delta_rx_varp = np.random.default_rng(4567).uniform(low=-2.4, high=2.4, size=(7, 3))
        delta_time = np.random.default_rng(5678).uniform(low=-0.0001, high=0.0001, size=(7, 2))
        clk_sf = np.random.default_rng(5678).uniform(low=-0.0000001, high=0.0000001, size=(7, 2))

        print('----- Table for testSceneToImageWithAPOs-----')
        for ii in range(scene_coords.shape[0]):
            for jj in range(-1,9):
                if jj == -1: mask = [0, 0, 0, 0, 0, 0, 0, 0]
                if jj == 0: mask = [1, 0, 0, 0, 0, 0, 0, 0]
                if jj == 1: mask = [0, 1, 0, 0, 0, 0, 0, 0]
                if jj == 2: mask = [0, 0, 1, 0, 0, 0, 0, 0]
                if jj == 3: mask = [0, 0, 0, 1, 0, 0, 0, 0]
                if jj == 4: mask = [0, 0, 0, 0, 1, 0, 0, 0]
                if jj == 5: mask = [0, 0, 0, 0, 0, 1, 0, 0]
                if jj == 6: mask = [0, 0, 0, 0, 0, 0, 1, 0]
                if jj == 7: mask = [0, 0, 0, 0, 0, 0, 0, 1]
                if jj == 8: mask = [1, 1, 1, 1, 1, 1, 1, 1]

                apos = sicdproj.AdjustableParameterOffsets(
                    delta_Xmt_SCP_COA=mask[0]*delta_tx_arp[ii],
                    delta_VXmt=mask[1]*delta_tx_varp[ii],
                    delta_tx_SCP_COA=mask[2]*delta_time[ii,0],
                    f_Clk_X_SF=mask[3]*clk_sf[ii,0],
                    delta_Rcv_SCP_COA=mask[4]*delta_rx_arp[ii],
                    delta_VRcv=mask[5]*delta_rx_varp[ii],
                    delta_tr_SCP_COA=mask[6]*delta_time[ii,1],
                    f_Clk_R_SF=mask[7]*clk_sf[ii,1])

                delta_r = apos.delta_tr_SCP_COA * sarkit._constants.speed_of_light/2
                im_coords, delta_gp, success = _calc.scene_to_image(proj_metadata, scene_coords[ii], delta_gp_s2i=0.0000001, adjust_param_offsets=apos)
                tag = '' if success else ' // failure'
                print('        ' +
                      '%17.14g, %17.14g, %17.14g, '%(*scene_coords[ii],) +
                      '%17.14g, %17.14g, %17.14g, '%(*apos.delta_Xmt_SCP_COA,) +
                      '%17.14g, %17.14g, %17.14g, '%(*apos.delta_VXmt,) +
                      '%20.14g, '%(apos.delta_tx_SCP_COA) +
                      '%20.14g, '%(apos.f_Clk_X_SF) +
                      '%17.14g, %17.14g, %17.14g, '%(*apos.delta_Rcv_SCP_COA,) +
                      '%17.14g, %17.14g, %17.14g, '%(*apos.delta_VRcv,) +
                      '%20.14g, '%(apos.delta_tr_SCP_COA) +
                      '%20.14g, '%(apos.f_Clk_R_SF) +
                      '%17.14g, %17.14g, '%(*im_coords,) +
                      tag)


def random_covariance_matrix(n):
    mat = np.zeros((n,n))
    for ii in range(n):
        for jj in range(ii,n):
            val = ((np.random.randint(0,2**32-1) % 1024) - 512.) / 32.
            if ii == jj:
                mat[ii,jj] = abs(val)
            else:
                mat[ii,jj] = mat[jj,ii] = val
    return mat

def generate_errorProp(sicd_xmltree):
    #scov = sicdproj.compute_i2s_error(np.eye(2), np.eye(2), 1.0, smats)
    #icov = sicdproj.compute_s2i_error(np.eye(2), np.eye(3), smats)

    proj_metadata = sicdproj.MetadataParams.from_xml(sicd_xmltree)
    apoparams = sicdproj.ApoErrorParams.from_xml(sicd_xmltree)
    err_stats = sicdproj.ErrorStatParams.from_xml(sicd_xmltree)

    #proj_set = sicdproj.compute_projection_sets(proj_metadata, [0, 0])
    proj_set = sicdproj.compute_projection_sets(proj_metadata, [1000, 2000])
    sens_mat = sicdproj.compute_sensitivity_matrices(proj_metadata)

    if proj_metadata.Collect_Type == 'MONOSTATIC':
        np.random.seed(1357)
        pvCov = random_covariance_matrix(7)
        C_AIF_APV = pvCov[:6,:6]
        VAR_RB = pvCov[6,6]
        VAR_CLK_SF = random_covariance_matrix(1)[0,0] * 1e-12
        VAR_TROP = random_covariance_matrix(1)[0,0]
        VAR_IONO = random_covariance_matrix(1)[0,0]
        C_UI = random_covariance_matrix(2)

        frameTypes = ["ECF", "RIC_ECF", "RIC_ECI"]

        print('----- Table for testComponentErrors -----')
        for aif in frameTypes:
            c_rgaz = sicdproj.compute_composite_error_no_apo_mono(
                proj_set, sens_mat,
                sicdproj.ErrorStatParams(
                    component_mono=sicdproj.ComponentErrorStatMono(
                        C_AIF_APV=C_AIF_APV,
                        AIF=aif,
                        VAR_RB=VAR_RB,
                        VAR_CLK_SF=VAR_CLK_SF,
                        VAR_TROP=VAR_TROP,
                        VAR_IONO=VAR_IONO,
                    ),
                    C_UI=C_UI,
                ),
            )
            print('        %17.14g, %17.14g, %17.14g, %17.14g,'%raster(c_rgaz))


        np.random.seed(1357)
        C_APOM = random_covariance_matrix(8)
        C_APOM[6:,:] *= 1e-9
        C_APOM[:,6:] *= 1e-9

        c_rgaz = sicdproj.compute_composite_error_apo_mono(
            sens_mat,
            sicdproj.ApoErrorParams(
                C_APOM=C_APOM,
            ),
        )
        print('----- Table for testComponentApoErrors -----')
        print('        %17.14g, %17.14g, %17.14g, %17.14g,'%raster(c_rgaz))


        np.random.seed(1357)
        C_SCP_RGAZ = random_covariance_matrix(2)

        c_rgaz = sicdproj.compute_composite_error_no_apo_mono(
            proj_set, sens_mat,
            sicdproj.ErrorStatParams(
                C_SCP_RGAZ=C_SCP_RGAZ,
            ),
        )
        print('----- Table for testCompositeErrors -----')
        print('        %17.14g, %17.14g, %17.14g, %17.14g,'%raster(C_SCP_RGAZ))
        print('        %17.14g, %17.14g, %17.14g, %17.14g,'%raster(c_rgaz))


        np.random.seed(1357)
        C_SCPAPO_RGAZ = random_covariance_matrix(2)

        c_rgaz = sicdproj.compute_composite_error_apo_mono(
            sens_mat,
            sicdproj.ApoErrorParams(
                C_SCPAPO_RGAZ=C_SCPAPO_RGAZ,
            ),
        )
        print('----- Table for testCompositeApoErrors -----')
        print('        %17.14g, %17.14g, %17.14g, %17.14g,'%raster(C_SCPAPO_RGAZ))
        print('        %17.14g, %17.14g, %17.14g, %17.14g,'%raster(c_rgaz))


    elif proj_metadata.Collect_Type == 'BISTATIC':
        # TODO: can't figure out way to use np.random.MT19937 or random packages to do this
        np.random.seed(1357)
        pvCov = random_covariance_matrix(12)
        C_XIF_XPV = pvCov[:6,:6]
        C_RIF_RPV = pvCov[6:,6:]
        CC_XIF_RIF_XPV_RPV = pvCov[:6,6:]
        C_XRTF = random_covariance_matrix(4) * 1e-17
        C_ATM = random_covariance_matrix(2) * 1e-17
        C_UI = random_covariance_matrix(2)

        frameTypes = ["ECF", "RIC_ECF", "RIC_ECI"]

        print('----- Table for testComponentErrors -----')
        for xif in frameTypes:
            for rif in frameTypes:
                c_rgaz = sicdproj.compute_composite_error_no_apo_bi(
                    proj_set, sens_mat,
                    sicdproj.ErrorStatParams(
                        component_bi=sicdproj.ComponentErrorStatBi(
                            C_XIF_XPV=C_XIF_XPV,
                            XIF=xif,
                            C_RIF_RPV=C_RIF_RPV,
                            RIF=rif,
                            CC_XIF_RIF_XPV_RPV=CC_XIF_RIF_XPV_RPV,
                            C_XRTF=C_XRTF,
                            C_ATM=C_ATM,
                        ),
                        C_UI=C_UI,
                    ),
                )
                print('        %17.14g, %17.14g, %17.14g, %17.14g,'%raster(c_rgaz))


        np.random.seed(1357)
        C_APOXR = random_covariance_matrix(16)
        C_APOXR[6:8,:] *= 1e-9
        C_APOXR[:,6:8] *= 1e-9
        C_APOXR[14:16,:] *= 1e-9
        C_APOXR[:,14:16] *= 1e-9

        c_rgaz = sicdproj.compute_composite_error_apo_bi(
            sens_mat,
            sicdproj.ApoErrorParams(
                C_APOXR=C_APOXR,
            ),
        )
        print('----- Table for testComponentApoErrors -----')
        print('        %17.14g, %17.14g, %17.14g, %17.14g,'%raster(c_rgaz))


        np.random.seed(1357)
        C_SCP_RRdot = random_covariance_matrix(2)

        c_rgaz = sicdproj.compute_composite_error_no_apo_bi(
            proj_set, sens_mat,
            sicdproj.ErrorStatParams(
                C_SCP_RRdot=C_SCP_RRdot,
            ),
        )
        print('----- Table for testCompositeErrors -----')
        print('        %17.14g, %17.14g, %17.14g, %17.14g,'%raster(C_SCP_RRdot))
        print('        %17.14g, %17.14g, %17.14g, %17.14g,'%raster(c_rgaz))


        np.random.seed(1357)
        C_SCPAPO_RRdot = random_covariance_matrix(2)

        c_rgaz = sicdproj.compute_composite_error_apo_bi(
            sens_mat,
            sicdproj.ApoErrorParams(
                C_SCPAPO_RRdot=C_SCPAPO_RRdot,
            ),
        )
        print('----- Table for testCompositeApoErrors -----')
        print('        %17.14g, %17.14g, %17.14g, %17.14g,'%raster(C_SCPAPO_RRdot))
        print('        %17.14g, %17.14g, %17.14g, %17.14g,'%raster(c_rgaz))



    c_ilpt = np.array([[12.3456, 3.4567], [3.4567, 78.1234]])

    c_il_sel = np.array([[0.5, 0.1], [0.1, 0.6]])**2
    var_hae = 1.5**2
    c_i2s = sicdproj.compute_i2s_error(c_ilpt, c_il_sel, var_hae, sens_mat)

    print('----- Table 1 for testFinalError -----')
    print('        %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g, %17.14g,'%raster(c_i2s))

    c_pt_sel = np.array([[0.5, 0.1, 0.2], [0.1, 0.6, 0.3], [0.2, 0.3, 0.7]])**2
    c_s2i = sicdproj.compute_s2i_error(c_ilpt, c_pt_sel, sens_mat)

    print('----- Table 2 for testFinalError -----')
    print('        %17.14g, %17.14g, %17.14g, %17.14g,'%raster(c_s2i))

    pass


if __name__ == '__main__':
    # This script generates the comparison data for test_projection.cpp
    create_utest_data(sys.argv[1])

